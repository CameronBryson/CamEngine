#include "pch.hpp"
#include "Verification.hpp"

#include "Engine/Managers/GameManager.hpp"
#include "Engine/Managers/GraphicsManager.hpp"
#include "Engine/Scenes/TestScene.hpp"
#include "Engine/Util/EngineUtil.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

void verifyInput(GLFWwindow* window)
{
	using Input = engine_util;
	glfwSetWindowSize(window, 160, 120);
	ImGui::CreateContext();
	auto& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	require(ImGui_ImplGlfw_InitForOpenGL(window, true), "Initialize ImGui GLFW input fixture");
	Input::installInputCallbacks(window);
	require(ImGui_ImplOpenGL3_Init("#version 460"), "Initialize ImGui OpenGL fixture");
	GameManager::setGLFWWindow(window);
	GameManager::mGraphicsManager = std::make_unique<GraphicsManager>();
	struct Cleanup
	{
		~Cleanup()
		{
			GameManager::mGraphicsManager.reset();
			ImGui_ImplOpenGL3_Shutdown();
			ImGui_ImplGlfw_Shutdown();
			ImGui::DestroyContext();
			GameManager::setGLFWWindow(nullptr);
		}
	} cleanup;

	// Inject at the callbacks installed by GLFW and the backend without taking desktop focus.
	const auto keyCallback = glfwSetKeyCallback(window, nullptr);
	glfwSetKeyCallback(window, keyCallback);
	const auto mouseCallback = glfwSetMouseButtonCallback(window, nullptr);
	glfwSetMouseButtonCallback(window, mouseCallback);
	const auto focusCallback = glfwSetWindowFocusCallback(window, nullptr);
	glfwSetWindowFocusCallback(window, focusCallback);
	const auto cursorCallback = glfwSetCursorPosCallback(window, nullptr);
	glfwSetCursorPosCallback(window, cursorCallback);
	require(keyCallback && mouseCallback && focusCallback && cursorCallback, "ImGui callback chain must be installed");

	const auto key = [&](int code, int action) { keyCallback(window, code, 0, action, 0); };
	const auto mouse = [&](int button, int action) { mouseCallback(window, button, action, 0); };
	const auto focus = [&](int focused) { focusCallback(window, focused); };
	const auto cursor = [&](float x, float y) { cursorCallback(window, x, y); };

	TestScene scene;
	int value = 10;
	ImVec2 field;
	ImVec2 button;
	bool fieldActive = false;
	bool buttonActivated = false;
	bool openPopup = false;
	bool popupVisible = false;
	bool openModal = false;
	bool closeModal = false;
	const auto frame = [&](bool updateScene = true) {
		GameManager::beginInputFrame();
		if (updateScene)
			scene.update(0.25f);
		ImGui::SetNextWindowPos({ 0, 0 });
		ImGui::SetNextWindowSize({ 120, 85 });
		ImGui::Begin("Input fixture");
		ImGui::InputInt("Value", &value);
		field = ImGui::GetItemRectMin();
		fieldActive = ImGui::IsItemActive();
		buttonActivated |= ImGui::Button("Ordinary button");
		button = ImGui::GetItemRectMin();
		if (openPopup)
			ImGui::OpenPopup("Input popup");
		popupVisible = ImGui::BeginPopup("Input popup");
		if (popupVisible)
		{
			ImGui::TextUnformatted("Input popup");
			ImGui::EndPopup();
		}
		ImGui::End();
		if (openModal)
			ImGui::OpenPopup("Keyboard modal");
		if (ImGui::BeginPopupModal("Keyboard modal", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted("Keyboard modal");
			if (closeModal)
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		ImGui::EndFrame();
	};

	focus(GLFW_TRUE);
	cursor(155, 115);
	frame();
	for (int tap = 0; tap < 2; ++tap)
	{
		key(GLFW_KEY_R, GLFW_PRESS);
		key(GLFW_KEY_R, GLFW_RELEASE);
	}
	frame(false);
	require(!io.WantCaptureKeyboard && Input::keyPressCount(GLFW_KEY_R) == 2 &&
			Input::wasKeyReleased(GLFW_KEY_R) && !Input::isKeyHeld(GLFW_KEY_R), "Two same-poll R taps must retain both edges");
	key(GLFW_KEY_R, GLFW_PRESS);
	frame(false);
	require(Input::keyPressCount(GLFW_KEY_R) == 1 && Input::isKeyHeld(GLFW_KEY_R), "One initial R press");
	key(GLFW_KEY_R, GLFW_REPEAT);
	frame();
	require(Input::keyPressCount(GLFW_KEY_R) == 0 && Input::isKeyHeld(GLFW_KEY_R), "Holding or repeating R cannot reload");
	key(GLFW_KEY_R, GLFW_RELEASE);
	frame();
	require(Input::wasKeyReleased(GLFW_KEY_R) && !Input::isKeyHeld(GLFW_KEY_R), "Release must clear R");
	frame();
	require(!Input::wasKeyReleased(GLFW_KEY_R), "The release edge lasts one frame");

	key(GLFW_KEY_W, GLFW_PRESS);
	frame();
	const auto firstPosition = scene.mCurrentCamera.mPosition;
	frame();
	require(Input::isKeyHeld(GLFW_KEY_W) && Input::keyPressCount(GLFW_KEY_W) == 0 &&
			nearlyEqual(firstPosition.z - scene.mCurrentCamera.mPosition.z, 1.25f), "Held W moves on successive frames");

	cursor(field.x + 8, field.y + 8);
	frame();
	require(io.WantCaptureMouse, "ImGui captures the mouse over its panel");
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	frame();
	require(!Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT) &&
			glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_NORMAL, "A UI-owned right press cannot start mouse look");
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
	frame();
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	frame();
	require(fieldActive, "Click activates the ImGui numeric field");
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	frame();
	require(io.WantCaptureKeyboard && !Input::isKeyHeld(GLFW_KEY_W) && Input::wasKeyReleased(GLFW_KEY_W),
			"Active field must cancel held scene movement");
	const auto editingPosition = scene.mCurrentCamera.mPosition;
	const auto yaw = scene.mCurrentCamera.mYaw;
	key(GLFW_KEY_LEFT, GLFW_PRESS);
	key(GLFW_KEY_R, GLFW_PRESS);
	frame(false);
	require(io.WantCaptureKeyboard && ImGui::IsKeyDown(ImGuiKey_LeftArrow) && Input::keyPressCount(GLFW_KEY_R) == 0,
			"ImGui receives arrows while the scene receives no reload press");
	scene.update(0.25f);
	require(nearlyEqual(scene.mCurrentCamera.mYaw, yaw) && scene.mCurrentCamera.mPosition == editingPosition,
			"Typing in the numeric field leaves the scene camera still");
	key(GLFW_KEY_LEFT, GLFW_RELEASE);
	key(GLFW_KEY_R, GLFW_RELEASE);
	frame();
	key(GLFW_KEY_ESCAPE, GLFW_PRESS);
	frame();
	require(io.WantCaptureKeyboard && Input::keyPressCount(GLFW_KEY_ESCAPE) == 0 && !fieldActive &&
			!glfwWindowShouldClose(window),
			"Escape leaves the active field without delivering a scene press");
	key(GLFW_KEY_ESCAPE, GLFW_RELEASE);
	cursor(155, 115);
	frame();
	require(!io.WantCaptureKeyboard && !Input::isKeyHeld(GLFW_KEY_W), "Releasing UI capture requires a fresh W press");
	key(GLFW_KEY_W, GLFW_RELEASE);
	key(GLFW_KEY_ESCAPE, GLFW_PRESS);
	frame();
	require(Input::keyPressCount(GLFW_KEY_ESCAPE) == 1 && glfwWindowShouldClose(window),
			"Uncaptured Escape closes the window");
	glfwSetWindowShouldClose(window, GLFW_FALSE);
	key(GLFW_KEY_ESCAPE, GLFW_RELEASE);
	frame();

	key(GLFW_KEY_W, GLFW_PRESS);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	frame();
	require(Input::isKeyHeld(GLFW_KEY_W) && Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT) &&
			glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED, "Uncaptured right drag starts mouse look");
	cursor(field.x + 8, field.y + 8);
	frame();
	require(Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT), "Scene-owned right drag continues across the UI");
	key(GLFW_KEY_R, GLFW_PRESS);
	focus(GLFW_FALSE);
	focus(GLFW_TRUE);
	frame();
	require(!Input::isKeyHeld(GLFW_KEY_W) && Input::wasKeyReleased(GLFW_KEY_W) &&
			!Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT) && Input::wasMouseButtonReleased(GLFW_MOUSE_BUTTON_RIGHT) &&
			Input::keyPressCount(GLFW_KEY_R) == 0 && glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_NORMAL,
			"Even same-poll refocus cancels held input, discards the pending reload and restores the cursor");
	cursor(155, 115);
	frame();
	key(GLFW_KEY_W, GLFW_PRESS);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	frame();
	require(Input::isKeyHeld(GLFW_KEY_W) && Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT),
			"Fresh input is accepted after refocus");
	key(GLFW_KEY_W, GLFW_RELEASE);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
	frame();
	require(!Input::isKeyHeld(GLFW_KEY_W) && !Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT) &&
			glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_NORMAL, "Release ends movement and mouse look");

	for (const bool deferClick : { false, true })
	{
		cursor(155, 115);
		frame();
		require(!io.WantCaptureMouse && !io.WantCaptureKeyboard && !fieldActive,
				"Activation control begins with keyboard and mouse available to the scene");
		if (deferClick)
			key(GLFW_KEY_F1, GLFW_PRESS);
		cursor(field.x + 8, field.y + 8);
		mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
		key(GLFW_KEY_R, GLFW_PRESS);
		if (!deferClick)
			key(GLFW_KEY_LEFT, GLFW_PRESS);
		key(GLFW_KEY_ESCAPE, GLFW_PRESS);
		const float before = scene.mCurrentCamera.mYaw;
		frame(false);
		if (deferClick)
		{
			// ImGui processes the earlier key first and defers this mouse move and click.
			require(!fieldActive && Input::keyPressCount(GLFW_KEY_F1) == 1 &&
					Input::keyPressCount(GLFW_KEY_R) == 0 && !Input::isKeyHeld(GLFW_KEY_LEFT) &&
					!glfwWindowShouldClose(window), "Keys after a deferred click must wait for its ownership");
			frame(false);
		}
		require(fieldActive && Input::keyPressCount(GLFW_KEY_R) == 0 && !Input::isKeyHeld(GLFW_KEY_LEFT) &&
				Input::keyPressCount(GLFW_KEY_ESCAPE) == 0 && !glfwWindowShouldClose(window),
				"Keys after the activation click belong to ImGui even before it advertises keyboard capture");
		scene.update(0.25f);
		require(nearlyEqual(scene.mCurrentCamera.mYaw, before), "Activation-poll Left Arrow cannot rotate the camera");
		frame();
		require(ImGui::IsKeyDown(ImGuiKey_Escape) && !glfwWindowShouldClose(window),
				"ImGui receives the queued Escape while the app stays open");
		if (!deferClick)
		{
			require(ImGui::IsKeyDown(ImGuiKey_LeftArrow), "ImGui receives the queued Left Arrow");
			key(GLFW_KEY_LEFT, GLFW_RELEASE);
		}
		if (deferClick)
			key(GLFW_KEY_F1, GLFW_RELEASE);
		key(GLFW_KEY_R, GLFW_RELEASE);
		key(GLFW_KEY_ESCAPE, GLFW_RELEASE);
		mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
		frame();
		// Check dismissal after InputText has established its own shortcut route.
		require(!ImGui::IsKeyDown(ImGuiKey_Escape), "ImGui receives the matching Escape release");
		if (fieldActive)
		{
			key(GLFW_KEY_ESCAPE, GLFW_PRESS);
			frame();
			require(!fieldActive && !glfwWindowShouldClose(window), "A fresh Escape dismisses the active field");
			key(GLFW_KEY_ESCAPE, GLFW_RELEASE);
			frame();
		}
	}

	cursor(155, 115);
	frame();
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	key(GLFW_KEY_R, GLFW_PRESS);
	key(GLFW_KEY_R, GLFW_RELEASE);
	frame(false);
	require(!io.WantCaptureMouse && Input::keyPressCount(GLFW_KEY_R) == 1 && Input::wasKeyReleased(GLFW_KEY_R),
			"An uncaptured primary click leaves subsequent rapid R taps available to the scene");
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	frame();
	std::cout << "R04 GLFW/ImGui capture, rapid taps, held movement, repeat, Escape and focus PASS\n";
	frame(); // Deliver the remaining key and button releases from the rapid tap.

	const ImVec2 outside(155, 115);
	const ImVec2 inside(field.x + 8, field.y + 8);
	const auto moveCursor = [&](ImVec2 position) { cursor(position.x, position.y); };
	const auto requireDrag = [&](bool held, const char* reason) {
		require(Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_RIGHT) == held &&
				glfwGetInputMode(window, GLFW_CURSOR) == (held ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL), reason);
	};
	for (const bool intoPanel : { true, false })
	{
		const auto origin = intoPanel ? outside : inside;
		moveCursor(origin);
		frame();
		require(io.WantCaptureMouse == !intoPanel && !io.WantCaptureKeyboard, "Deferred right press starts with known capture");
		const auto yawBeforePress = scene.mCurrentCamera.mYaw;
		const auto pitchBeforePress = scene.mCurrentCamera.mPitch;
		key(GLFW_KEY_F1, GLFW_PRESS);
		moveCursor(intoPanel ? inside : outside);
		mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
		mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
		frame();
		require(!ImGui::IsMouseDown(ImGuiMouseButton_Right) && Input::keyPressCount(GLFW_KEY_F1) == 1,
				"An earlier key reaches the scene while ImGui defers the cursor move and right press");
		requireDrag(false, "A deferred right press cannot lock the cursor before ownership is known");
		frame();
		require(ImGui::IsMouseDown(ImGuiMouseButton_Right) && io.WantCaptureMouse == intoPanel,
				"ImGui processes the deferred right press at the destination");
		requireDrag(!intoPanel, "The deferred right press follows the ownership of its own ImGui event");
		require(nearlyEqual(scene.mCurrentCamera.mYaw, yawBeforePress) && nearlyEqual(scene.mCurrentCamera.mPitch, pitchBeforePress),
				"Waiting for ownership and starting a drag leave the initial camera orientation intact");
		moveCursor(origin);
		frame();
		requireDrag(!intoPanel, "Crossing the panel leaves each established right press with its original owner");
		mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
		key(GLFW_KEY_F1, GLFW_RELEASE);
		frame();
		requireDrag(false, "Releasing a resolved right press restores the normal cursor");
		require(Input::wasMouseButtonReleased(GLFW_MOUSE_BUTTON_RIGHT) == !intoPanel,
				"Only a scene-owned right press reports a scene release");
		frame(); // ImGui defers F1's release behind the right-button release.
	}

	moveCursor(inside);
	frame();
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	frame();
	moveCursor(outside);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	frame();
	require(ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsMouseDown(ImGuiMouseButton_Right) && io.WantCaptureMouse,
			"An earlier UI left press keeps aggregate mouse capture while a new right press lands outside");
	requireDrag(true, "A new scene right press keeps its own owner alongside an older UI left press");
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	frame();
	requireDrag(true, "Releasing the other button leaves the scene right drag active");
	key(GLFW_KEY_F1, GLFW_PRESS);
	moveCursor(inside);
	mouse(GLFW_MOUSE_BUTTON_MIDDLE, GLFW_PRESS);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
	frame();
	require(!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && ImGui::IsMouseDown(ImGuiMouseButton_Right),
			"ImGui defers the middle press and right release together");
	requireDrag(false, "The physical right release ends the scene drag while another press waits for ownership");
	require(Input::wasMouseButtonReleased(GLFW_MOUSE_BUTTON_RIGHT), "The unblocked right release edge reaches the scene");
	frame();
	mouse(GLFW_MOUSE_BUTTON_MIDDLE, GLFW_RELEASE);
	key(GLFW_KEY_F1, GLFW_RELEASE);
	frame();
	if (fieldActive)
	{
		key(GLFW_KEY_ESCAPE, GLFW_PRESS);
		frame();
		key(GLFW_KEY_ESCAPE, GLFW_RELEASE);
		frame();
	}

	moveCursor(inside);
	frame();
	key(GLFW_KEY_W, GLFW_PRESS);
	frame();
	require(Input::isKeyHeld(GLFW_KEY_W), "The release control starts with scene movement held");
	const auto positionBeforeRelease = scene.mCurrentCamera.mPosition;
	key(GLFW_KEY_F1, GLFW_PRESS);
	moveCursor(outside);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	key(GLFW_KEY_W, GLFW_RELEASE);
	frame();
	require(!ImGui::IsMouseDown(ImGuiMouseButton_Right), "Release control starts with a deferred right press");
	require(Input::wasKeyReleased(GLFW_KEY_W) && !Input::isKeyHeld(GLFW_KEY_W) &&
			scene.mCurrentCamera.mPosition == positionBeforeRelease, "A held key stops moving the camera while press ownership waits");
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
	frame();
	require(ImGui::IsMouseDown(ImGuiMouseButton_Right), "ImGui processes the press before its queued release");
	requireDrag(false, "A scene press released before ownership was known never locks the cursor");
	key(GLFW_KEY_F1, GLFW_RELEASE);
	frame();

	for (const bool freshPress : { false, true })
	{
		moveCursor(outside);
		frame();
		key(GLFW_KEY_F1, GLFW_PRESS);
		moveCursor(inside);
		mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
		frame();
		require(!ImGui::IsMouseDown(ImGuiMouseButton_Right), "Focus control starts with a deferred right press");
		focus(GLFW_FALSE);
		focus(GLFW_TRUE);
		moveCursor(outside);
		if (freshPress)
			mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
		frame();
		require(ImGui::IsMouseDown(ImGuiMouseButton_Right) == freshPress && !Input::isKeyHeld(GLFW_KEY_F1),
				"Same-poll refocus discards the old UI press and accepts a distinct fresh press when present");
		requireDrag(freshPress, "A pre-blur press cannot claim a scene drag after refocus");
		mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
		frame();
		requireDrag(false, "The cursor remains normal after the focus control ends");
	}

	io.SetAppAcceptingEvents(false);
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	io.SetAppAcceptingEvents(true);
	key(GLFW_KEY_R, GLFW_PRESS);
	key(GLFW_KEY_R, GLFW_RELEASE);
	frame(false);
	require(Input::keyPressCount(GLFW_KEY_R) == 1 && !ImGui::IsMouseDown(ImGuiMouseButton_Left),
			"An ignored ImGui mouse press cannot block a later scene tap");
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	frame();
	frame();

	moveCursor(outside);
	frame();
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	frame();
	moveCursor(inside);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	frame();
	require(ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsMouseDown(ImGuiMouseButton_Right) && !io.WantCaptureMouse,
			"An earlier scene left press leaves aggregate capture false while a new right press lands inside");
	requireDrag(false, "An older scene-owned button cannot grant mouse look to a new UI right press");
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
	frame();

	moveCursor(inside);
	frame();
	openPopup = true;
	frame();
	openPopup = false;
	moveCursor(outside);
	frame();
	require(popupVisible && io.WantCaptureMouse, "An open popup owns clicks outside the panel");
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
	frame();
	require(ImGui::IsMouseDown(ImGuiMouseButton_Right), "ImGui processes the right press while the popup is open");
	requireDrag(false, "Popup capture keeps the outside right press from starting a scene drag");
	mouse(GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
	frame();
	std::cout << "R04 deferred pointer ownership, overlapping buttons, release and focus boundaries PASS\n";

	const auto clickPrimary = [&] {
		mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
		mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	};
	const auto tapReload = [&] {
		key(GLFW_KEY_R, GLFW_PRESS);
		key(GLFW_KEY_R, GLFW_RELEASE);
	};

	// Finish the popup case before clicking the ordinary button used in the independent review.
	clickPrimary();
	frame();
	frame();
	moveCursor({ button.x + 6, button.y + 6 });
	frame();
	require(io.WantCaptureMouse && !io.WantCaptureKeyboard && !popupVisible && !buttonActivated,
			"Mixed ownership starts on an inactive ordinary button");
	require(!GameManager::mGraphicsManager->getShader("PointShadowMap"), "No prior input may have attempted a reload");
	std::cout << "R04 mixed-poll scene reload\n" << std::flush;
	clickPrimary();
	moveCursor(outside);
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
	tapReload();
	std::size_t mixedPresses = 0;
	bool sawUIClick = false;
	bool sawSceneClick = false;
	for (int i = 0; i < 6; ++i)
	{
		frame();
		const auto count = Input::keyPressCount(GLFW_KEY_R);
		if (count)
			require(Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_LEFT) && !io.WantCaptureKeyboard &&
					Input::wasKeyReleased(GLFW_KEY_R), "The scene tap dispatches only after scene ownership resolves");
		mixedPresses += count;
		sawUIClick |= io.MouseClicked[0] && io.MouseDownOwned[0];
		sawSceneClick |= io.MouseClicked[0] && !io.MouseDownOwned[0] && !io.WantCaptureKeyboard &&
			Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_LEFT);
	}
	require(sawUIClick && sawSceneClick && buttonActivated, "ImGui and the scene each receive their own click in order");
	require(mixedPresses == 1 && GameManager::mGraphicsManager->getShader("PointShadowMap"),
			"One mixed-ownership tap reaches the scene and reloads its shaders exactly once");
	mouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
	frame();

	// Route three taps around two ownership changes in one poll. The middle tap belongs to the editor.
	clickPrimary();
	tapReload();
	moveCursor(inside);
	clickPrimary();
	tapReload();
	moveCursor(outside);
	clickPrimary();
	tapReload();
	frame(false);
	require(Input::keyPressCount(GLFW_KEY_R) == 1 && Input::wasKeyReleased(GLFW_KEY_R),
			"A tap after a complete scene click dispatches immediately, before the later UI click");
	std::size_t laterPresses = 0;
	bool sawEditor = false;
	bool sawClickAway = false;
	for (int i = 0; i < 14; ++i)
	{
		frame(false);
		sawEditor |= fieldActive && io.WantCaptureKeyboard;
		if (io.MouseClicked[0] && !io.MouseDownOwned[0] && io.WantCaptureKeyboard)
		{
			sawClickAway = true;
			require(!fieldActive && Input::keyPressCount(GLFW_KEY_R) == 0,
					"A scene click that dismisses an editor waits for the next keyboard capture result");
		}
		const auto count = Input::keyPressCount(GLFW_KEY_R);
		if (count)
			require(sawClickAway && !io.WantCaptureKeyboard && Input::wasKeyReleased(GLFW_KEY_R),
					"Only the tap after clicking away reaches the scene");
		laterPresses += count;
	}
	require(sawEditor && sawClickAway && laterPresses == 1 && !fieldActive,
			"Scene, editor and scene ownership each apply to their own portion of one poll");

	openModal = true;
	frame();
	openModal = false;
	frame();
	require(io.WantCaptureKeyboard && io.WantCaptureMouse, "The modal owns keyboard input and outside clicks");
	clickPrimary();
	tapReload();
	bool modalReceivedR = false;
	for (int i = 0; i < 6; ++i)
	{
		frame(false);
		modalReceivedR |= ImGui::IsKeyDown(ImGuiKey_R);
		require(io.WantCaptureKeyboard && Input::keyPressCount(GLFW_KEY_R) == 0 &&
				!Input::isMouseButtonHeld(GLFW_MOUSE_BUTTON_LEFT),
				"An outside click cannot give the scene keys while a modal still claims them");
	}
	require(modalReceivedR, "The modal input reaches ImGui");
	closeModal = true;
	frame();
	frame();
	tapReload();
	frame(false);
	require(!io.WantCaptureKeyboard && Input::keyPressCount(GLFW_KEY_R) == 1,
			"Pending transitions drain and a fresh tap reaches the scene after the modal closes");
	std::cout << "R04 ordered keyboard ownership, editor handoff and mixed-poll reload PASS\n";
}
