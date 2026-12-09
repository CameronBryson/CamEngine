#include "pch.hpp"
#include "Engine/Managers/GameManager.hpp"
#include "Engine/Util/AppPaths.hpp"
#include "Engine/Util/Logging.hpp"
#include "TestScene.hpp"
#include <cstdio>
#include <cstdlib>
#include <exception>

namespace
{
	bool checkResourceDirectory(const std::filesystem::path& directory)
	{
		std::error_code error;
		if (std::filesystem::is_directory(directory, error))
			return true;

		std::fprintf(stderr, "CamEngine: Required resource directory '%s' is unavailable: %s\n",
					 directory.string().c_str(), error ? error.message().c_str() : "not a directory");
		return false;
	}
}

int main()
{
	const AppPaths* paths;
	try
	{
		paths = &appPaths();
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "CamEngine: could not resolve application paths: %s\n", error.what());
		return EXIT_FAILURE;
	}

	const auto logDirectory = paths->state.empty() ? std::filesystem::path{} : paths->state / "logs";
	if (!logging::init(logDirectory))
		return EXIT_FAILURE;
	if (!checkResourceDirectory(paths->shaders) || !checkResourceDirectory(paths->assets))
	{
		logging::shutdown();
		return EXIT_FAILURE;
	}
	LOG_INFO(logging::gEngineLogger, "Starting application");
	
	
	// Initialize engine systems
	LOG_INFO(logging::gEngineLogger, "Initializing engine systems");
	if (!GameManager::firstInit())
	{
		std::fprintf(stderr, "CamEngine: Required shader programs could not be loaded from '%s'\n",
					 paths->shaders.string().c_str());
		GameManager::finalShutdown();
		logging::shutdown();
		return EXIT_FAILURE;
	}
	
	// Load and initialize the test scene
	LOG_INFO(logging::gEngineLogger, "Creating test scene");
	GameManager::mCurrentScene = std::make_unique<TestScene>();
	
	// Initialize the scene
	LOG_INFO(logging::gEngineLogger, "Initializing scene");
	GameManager::init();
	
	// Run the game loop
	LOG_INFO(logging::gEngineLogger, "Entering main loop");
	GameManager::gameLoop();
	
	// Perform an orderly shutdown
	LOG_INFO(logging::gEngineLogger, "Shutting down");
	GameManager::shutdown();
	GameManager::finalShutdown();
	
	// Clean up systems
	logging::shutdown();
	
	return EXIT_SUCCESS;
}
