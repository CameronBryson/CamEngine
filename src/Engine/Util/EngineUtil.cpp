#include "pch.hpp"
#include "EngineUtil.hpp"

#include "imgui_impl_glfw.h"
#include "imgui_internal.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace
{
	enum class MouseOwner { Pending, Scene, UI, Discarded };

	struct KeyState
	{
		bool held = false;
		bool released = false;
		std::size_t presses = 0;
	};

	struct MouseState
	{
		bool down = false;
		bool releasePending = false;
		bool held = false;
		bool released = false;
		unsigned int pressSequence = 0;
		MouseOwner pressOwner = MouseOwner::Discarded;
	};

	struct InputEvent
	{
		int code;
		bool pressed;
		bool mouse = false;
		unsigned int pressSequence = 0;
		std::optional<unsigned int> imguiEventId;
		MouseOwner mouseOwner = MouseOwner::Pending;
		int resolvedFrame = -1;
	};

	std::array<KeyState, GLFW_KEY_LAST + 1> keys;
	std::array<MouseState, GLFW_MOUSE_BUTTON_LAST + 1> mouseButtons;
	std::vector<InputEvent> pending;
	bool focused = false;
	bool lostFocus = false;

	// The pinned ImGui GLFW backend queues modifiers first and the mouse transition last.
	// An ignored transition (including a duplicate) supplies no mouse event to match.
	std::optional<unsigned int> queuedMouseTransition(const ImGuiContext& gui, int previousSize, int button, bool pressed)
	{
		if (gui.InputEventsQueue.Size > previousSize)
		{
			const auto& event = gui.InputEventsQueue.back();
			if (event.Type == ImGuiInputEventType_MouseButton && event.MouseButton.Button == button &&
				event.MouseButton.Down == pressed)
				return event.EventId;
		}
		return std::nullopt;
	}

	void resolveMouseOwner(const ImGuiContext& gui, InputEvent& mouse)
	{
		if (mouse.mouseOwner != MouseOwner::Pending)
			return;

		// GLFW buttons beyond ImGui's supported range have no corresponding UI event.
		if (!mouse.imguiEventId)
			mouse.mouseOwner = gui.IO.WantCaptureMouse ? MouseOwner::UI : MouseOwner::Scene;
		else
		{
			const auto matches = [&](const ImGuiInputEvent& event) { return event.EventId == *mouse.imguiEventId; };
			if (std::ranges::any_of(gui.InputEventsTrail, matches))
			{
				const bool accepted = mouse.pressed ? gui.IO.MouseClicked[mouse.code] : gui.IO.MouseReleased[mouse.code];
				if (accepted)
					mouse.mouseOwner = gui.IO.MouseDownOwned[mouse.code] ? MouseOwner::UI : MouseOwner::Scene;
				else
					mouse.mouseOwner = MouseOwner::Discarded;
			}
			else if (!std::ranges::any_of(gui.InputEventsQueue, matches))
				mouse.mouseOwner = MouseOwner::Discarded;
		}
		if (mouse.mouseOwner != MouseOwner::Pending)
			mouse.resolvedFrame = gui.FrameCount;
	}
}

void engine_util::installInputCallbacks(GLFWwindow* window)
{
	keys = {};
	mouseButtons = {};
	pending.clear();
	focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
	lostFocus = false;
	// Install around the ImGui callbacks. The backend restores its previous callbacks on shutdown.
	glfwSetKeyCallback(window, [](GLFWwindow* window, int key, int scancode, int action, int mods) {
		if (focused && key >= 0 && key <= GLFW_KEY_LAST && (action == GLFW_PRESS || action == GLFW_RELEASE))
			pending.push_back({ .code = key, .pressed = action == GLFW_PRESS });
		ImGui_ImplGlfw_KeyCallback(window, key, scancode, action, mods);
	});
	glfwSetMouseButtonCallback(window, [](GLFWwindow* window, int button, int action, int mods) {
		const auto& gui = *ImGui::GetCurrentContext();
		const int previousSize = gui.InputEventsQueue.Size;
		ImGui_ImplGlfw_MouseButtonCallback(window, button, action, mods);
		if (!focused || button < 0 || button > GLFW_MOUSE_BUTTON_LAST)
			return;

		auto& state = mouseButtons[button];
		if (action == GLFW_RELEASE)
		{
			const auto eventId = queuedMouseTransition(gui, previousSize, button, false);
			if (state.down && eventId)
				pending.push_back({ .code = button, .pressed = false, .mouse = true, .imguiEventId = eventId });
			state.releasePending |= state.down;
			state.down = false;
			return;
		}
		if (action != GLFW_PRESS || state.down)
			return;

		const auto eventId = queuedMouseTransition(gui, previousSize, button, true);
		if (button < ImGuiMouseButton_COUNT && !eventId)
			return;
		state.down = true;
		pending.push_back({ button, true, true, ++state.pressSequence, eventId });
	});
	glfwSetWindowFocusCallback(window, [](GLFWwindow* window, int hasFocus) {
		focused = hasFocus == GLFW_TRUE;
		if (!focused)
		{
			pending.clear();
			lostFocus = true;
			for (auto& button : mouseButtons)
			{
				button.down = false;
				button.pressOwner = MouseOwner::Discarded;
			}

			// Flush both streams before the backend queues the focus loss. Otherwise a
			// stale press can consume a fresh press after same-poll refocus as a duplicate.
			auto& io = ImGui::GetIO();
			io.ClearEventsQueue();
			io.ClearInputKeys();
			io.ClearInputMouse();
		}
		ImGui_ImplGlfw_WindowFocusCallback(window, hasFocus);
		if (focused && lostFocus && glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE)
		{
			double x, y;
			glfwGetCursorPos(window, &x, &y);
			ImGui::GetIO().AddMousePosEvent(static_cast<float>(x), static_cast<float>(y));
		}
	});
}

void engine_util::routeInput()
{
	const auto& gui = *ImGui::GetCurrentContext();
	const bool cancelKeys = lostFocus || gui.IO.WantCaptureKeyboard;
	for (auto& key : keys)
	{
		key.presses = 0;
		key.released = cancelKeys && key.held;
		key.held &= !cancelKeys;
	}
	// Releases and focus loss end a drag even if another press is waiting for ImGui.
	for (auto& button : mouseButtons)
	{
		const bool cancel = lostFocus || button.releasePending;
		button.released = cancel && button.held;
		button.held &= !cancel;
		button.releasePending = false;
	}
	lostFocus = false;

	// ImGui snapshots keyboard capture before evaluating widgets. A pointer transition
	// that can change keyboard focus gates later key presses until the next snapshot.
	bool keyboardCapturePending = false;
	std::size_t next = 0;
	for (; next < pending.size(); ++next)
	{
		auto& event = pending[next];
		if (event.mouse)
		{
			auto& button = mouseButtons[event.code];
			// An unowned release cannot activate a UI widget. Physical release is
			// already reconciled above, even while ImGui still has it queued.
			if (!event.pressed && button.pressOwner != MouseOwner::UI)
				continue;

			resolveMouseOwner(gui, event);
			if (event.mouseOwner == MouseOwner::Pending)
				break;
			const bool sceneClickMayDismissUI = event.pressed && event.code == GLFW_MOUSE_BUTTON_LEFT &&
				event.mouseOwner == MouseOwner::Scene && gui.IO.WantCaptureKeyboard;
			keyboardCapturePending |= event.imguiEventId && event.resolvedFrame == gui.FrameCount &&
				(event.mouseOwner == MouseOwner::UI || sceneClickMayDismissUI);

			if (event.pressed)
			{
				button.pressOwner = event.mouseOwner;
				if (event.mouseOwner == MouseOwner::Scene)
				{
					const bool stillDown = button.down && event.pressSequence == button.pressSequence;
					button.held |= stillDown;
					button.released |= !stillDown;
				}
			}
			continue;
		}

		if (event.pressed && keyboardCapturePending)
			break;

		auto& key = keys[event.code];
		if (!event.pressed)
		{
			key.released |= key.held;
			key.held = false;
		}
		else if (!key.held && !gui.IO.WantCaptureKeyboard)
		{
			key.held = true;
			++key.presses;
		}
	}

	// Remember pointer results before the trail resets, even when an earlier key
	// is waiting for a widget. An already held key still stops on physical key-up.
	for (std::size_t i = next; i < pending.size(); ++i)
	{
		auto& event = pending[i];
		if (event.mouse && event.imguiEventId)
			resolveMouseOwner(gui, event);
		else if (!event.mouse && !event.pressed)
		{
			auto& key = keys[event.code];
			key.released |= key.held;
			key.held = false;
		}
	}
	pending.erase(pending.begin(), pending.begin() + next);
}

bool engine_util::isKeyHeld(int key)
{
	return key >= 0 && key <= GLFW_KEY_LAST && keys[key].held;
}

std::size_t engine_util::keyPressCount(int key)
{
	return key >= 0 && key <= GLFW_KEY_LAST ? keys[key].presses : 0;
}

bool engine_util::wasKeyReleased(int key)
{
	return key >= 0 && key <= GLFW_KEY_LAST && keys[key].released;
}

bool engine_util::isMouseButtonHeld(int button)
{
	return button >= 0 && button <= GLFW_MOUSE_BUTTON_LAST && mouseButtons[button].held;
}

bool engine_util::wasMouseButtonReleased(int button)
{
	return button >= 0 && button <= GLFW_MOUSE_BUTTON_LAST && mouseButtons[button].released;
}
