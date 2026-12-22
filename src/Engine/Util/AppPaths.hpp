#pragma once

#include <filesystem>

struct AppPaths
{
	std::filesystem::path assets;
	std::filesystem::path environmentMaps;
	std::filesystem::path shaders;
	std::filesystem::path imguiDefaults;
	std::filesystem::path state;
};

// Resolve once at startup. An empty state path means only in-memory state is available.
const AppPaths& appPaths();
