#pragma once

#include <cstddef>

struct GLFWwindow;

class engine_util
{
public:
	// Install after the GLFW ImGui backend has registered its callbacks.
	static void installInputCallbacks(GLFWwindow* window);
	static void routeInput();

	static bool isKeyHeld(int key);
	static std::size_t keyPressCount(int key);
	static bool wasKeyReleased(int key);
	static bool isMouseButtonHeld(int button);
	static bool wasMouseButtonReleased(int button);
};
