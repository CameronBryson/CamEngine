#include "pch.hpp"
#include "Engine/Managers/GameManager.hpp"
#include "Engine/Util/Logging.hpp"
#include "TestScene.hpp"
#include <cstdlib>

int main()
{
	// Initialize logging first
	if (!logging::init(logging::LogLevel::Info))
		return EXIT_FAILURE;
	LOG_INFO(logging::gEngineLogger, "Starting application");
	
	
	// Initialize engine systems
	LOG_INFO(logging::gEngineLogger, "Initializing engine systems");
	GameManager::firstInit();
	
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
