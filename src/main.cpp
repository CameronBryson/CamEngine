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
	struct ApplicationShutdown
	{
		~ApplicationShutdown()
		{
			GameManager::finalShutdown();
			logging::shutdown();
		}
	} shutdown;

	if (!checkResourceDirectory(paths->shaders) || !checkResourceDirectory(paths->assets))
		return EXIT_FAILURE;

	try
	{
		LOG_INFO(logging::gEngineLogger, "Starting application");
		LOG_INFO(logging::gEngineLogger, "Initializing engine systems");
		GameManager::firstInit();
		GameManager::mCurrentScene = std::make_unique<TestScene>();
		GameManager::init();

		LOG_INFO(logging::gEngineLogger, "Entering main loop");
		GameManager::gameLoop();
		LOG_INFO(logging::gEngineLogger, "Shutting down");
		GameManager::shutdown();
		return EXIT_SUCCESS;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "CamEngine: %s\n", error.what());
		return EXIT_FAILURE;
	}
}
