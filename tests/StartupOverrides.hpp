#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>

namespace startup_fixture
{
	int initGlfw();
	GLFWwindow* createWindow(int width, int height, const char* title, GLFWmonitor* monitor, GLFWwindow* share);
	void destroyWindow(GLFWwindow* window);
	void terminateGlfw();
	int loadGl(GLADloadproc loader);
	bool initImGuiGlfw(GLFWwindow* window, bool installCallbacks);
	bool initImGuiOpenGl(const char* glslVersion);
}
