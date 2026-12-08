#include "pch.hpp"
#include <wtypes.h>

// Both the application and the OpenGL fixture link these executable exports.
extern "C" {
	__declspec(dllexport) DWORD NvOptimusEnablement = 1;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
