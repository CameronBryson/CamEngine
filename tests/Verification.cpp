#include "pch.hpp"
#include "Verification.hpp"

#include "Engine/Scenes/BaseScene.hpp"
#include "Engine/Scenes/TestScene.hpp"
#include "Engine/Managers/GameManager.hpp"
#include "Engine/Managers/GraphicsManager.hpp"
#include "Engine/Util/GameSettings.hpp"
#include "Engine/Util/OpenGLUtil.hpp"
#include "Engine/Util/Logging.hpp"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <cstdlib>

namespace
{
	void verifySceneCapture()
	{
		// StartupOverrides creates a hidden window. Dispatch only to its own
		// installed callbacks without generating any system keyboard events.
		struct Shutdown { ~Shutdown() { GameManager::finalShutdown(); } } shutdown;
		settings::window_width = 2000;
		settings::window_height = 1120;
		GameManager::firstInit();
		GameManager::mCurrentScene = std::make_unique<TestScene>();
		GameManager::init();
		auto& graphics = *GameManager::mGraphicsManager;
		graphics.getEnvironmentMap("default")->intensity = 0.25f;
		// Look down the atrium to cover a wide depth range and fine geometry.
		auto& camera = GameManager::mCurrentScene->mCurrentCamera;
		camera.mPosition = { 9.f, -3.4f, .2f };
		camera.mYaw = 180.f;
		camera.mPitch = 12.f;
		camera.mFov = 65.f;
		camera.updateCamera();
		auto* window = GameManager::getGLFWWindow();
		auto focus = glfwSetWindowFocusCallback(window, nullptr);
		glfwSetWindowFocusCallback(window, focus);
		auto key = glfwSetKeyCallback(window, nullptr);
		glfwSetKeyCallback(window, key);
		focus(window, GLFW_TRUE);
		for (int frame = 0; frame < 14; ++frame)
		{
			gl::beginFrame();
			if (frame == 11) key(window, GLFW_KEY_F12, 0, GLFW_PRESS, 0);
			if (frame == 12) key(window, GLFW_KEY_F12, 0, GLFW_REPEAT, 0);
			GameManager::beginInputFrame();
			GameManager::update(1.f / 60);
			GameManager::render(1.f / 60);
			gl::endFrame();
			glfwSwapBuffers(window);
		}
		for (const auto* name : { "Skybox", "Deferred" })
		{
			const auto program = graphics.getShader(name)->getID();
			const auto location = glGetUniformLocation(program, "iblIntensity");
			require(location >= 0, "Missing IBL intensity uniform");
			float intensity = 0.0f;
			glGetUniformfv(program, location, &intensity);
			require(intensity == 0.25f, "Renderer must upload the selected environment intensity");
		}
		GameManager::shutdown();
	}

	void verifyCamera()
	{
		Camera camera;
		const glm::vec3 point(0.0f, 0.0f, -5.0f);
		const auto viewX = [&] { return (camera.getViewMatrix() * glm::vec4(point, 1.0f)).x; };
		require(nearlyEqual(viewX(), 0.0f) && camera.isSphereInFrustum(point, 0.1f), "Initial camera view/frustum");
		camera.mPosition.x += 30.0f;
		expectBaselineFailure("CE-RUN-001", nearlyEqual(viewX(), 0.0f) && camera.isSphereInFrustum(point, 0.1f),
							  "direct position change leaves the view and frustum stale");
		camera.updateCamera();
		require(nearlyEqual(viewX(), -30.0f) && !camera.isSphereInFrustum(point, 0.1f), "Explicit camera refresh");
	}

	void verifyHierarchy()
	{
		BaseScene scene;
		auto& registry = scene.mEnttRegistry;
		const auto root = registry.create();
		const auto child = registry.create();
		const auto unlistedChild = registry.create();
		const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);
		const auto addTransform = [&](entt::entity entity, float x) {
			registry.emplace<CTransform>(entity, glm::vec3(x, 0.0f, 0.0f), identity, glm::vec3(1.0f));
		};
		addTransform(root, 1.0f);
		addTransform(child, 2.0f);
		addTransform(unlistedChild, 7.0f);
		registry.emplace<CParent>(child, root);
		registry.emplace<CParent>(unlistedChild, root);
		auto& children = registry.emplace<CChildren>(root).children;
		children = { child };

		scene.update(0.0f);
		const auto& childTransform = registry.get<CTransform>(child);
		require(nearlyEqual(childTransform.modelMatrix[3].x, 3.0f) &&
				nearlyEqual(childTransform.previousModelMatrix[3].x, 3.0f), "Seeded parent/child transform history");
		registry.get<CTransform>(root).position.x = 2.0f;
		scene.update(0.0f);
		require(nearlyEqual(childTransform.previousModelMatrix[3].x, 3.0f) &&
				nearlyEqual(childTransform.modelMatrix[3].x, 4.0f), "Previous/current transforms after an ordinary move");

		children.push_back(child);
		registry.get<CTransform>(root).position.x = 5.0f;
		scene.update(0.0f);
		require(nearlyEqual(childTransform.modelMatrix[3].x, 7.0f), "Current transform with a duplicated child edge");
		expectBaselineFailure("CE-RUN-003", nearlyEqual(childTransform.previousModelMatrix[3].x, 7.0f) &&
							  nearlyEqual(registry.get<CTransform>(unlistedChild).modelMatrix[3].x, 0.0f),
							  "duplicate edge overwrites history and omitted edge leaves child at identity");
	}

	void verifyImportInput(const std::filesystem::path& model)
	{
		Assimp::Importer importer;
		const auto* scene = importer.ReadFile(model.string(), 0);
		require(scene && scene->mRootNode && scene->mNumMeshes == 1, importer.GetErrorString());
		const auto* parent = scene->mRootNode->FindNode("Parent");
		const auto* child = scene->mRootNode->FindNode("Child");
		require(parent && child && child->mParent == parent && child->mNumMeshes == 1 &&
				nearlyEqual(parent->mTransformation.a4, 3.0f) && nearlyEqual(child->mTransformation.b4, 2.0f),
				"Assimp glTF hierarchy and translation inputs");
		require(scene->mMeshes[0]->mNumVertices == 3 && scene->mMeshes[0]->mNumFaces == 1,
				"Assimp triangle vertices and index data");
		std::cout << "Assimp source hierarchy and triangle PASS\n";
	}

	void verifyCpu(const std::filesystem::path& model)
	{
		verifyCamera();
		verifyHierarchy();
		verifyImportInput(model);
		using logging::LogLevel;
		require(logging::getGlobalLevel() == LogLevel::Warn, "Requested global Warn level");
		require(logging::getLoggerLevel("engine") == LogLevel::Warn &&
				logging::getLoggerLevel("graphics") == LogLevel::Warn &&
				logging::getLoggerLevel("resource") == LogLevel::Warn, "CE-RUN-008: startup loggers honor Warn");
		logging::setGlobalLevel(LogLevel::Trace);
		require(logging::getLoggerLevel("engine") == LogLevel::Trace, "Runtime Trace level");
		LOG_TRACE(logging::gEngineLogger, "Verification Trace visible");
		logging::setGlobalLevel(LogLevel::Warn);
		LOG_TRACE(logging::gEngineLogger, "Verification Trace filtered");
		std::cout << "CPU fixtures PASS\n";
	}

	void verifyLogging(std::string_view scenario)
	{
		using logging::LogLevel;
		const auto logDirectory = std::filesystem::current_path() / "logs";
		if (scenario == "registration-failure")
		{
			const auto existing = std::make_shared<spdlog::logger>("resource");
			spdlog::register_logger(existing);
			require(!logging::init(logDirectory, LogLevel::Warn), "Duplicate name must fail initialization");
			require(!spdlog::get("engine") && !spdlog::get("graphics") && spdlog::get("resource") == existing &&
					!logging::gEngineLogger && !logging::gGraphicsLogger && !logging::gResourceLogger,
					"Registration rollback must preserve the pre-existing logger");
			require(!std::filesystem::exists(logDirectory), "Registration failure must leave file destinations untouched");
			spdlog::drop("resource");
		}

		require(logging::init(logDirectory, LogLevel::Warn), "Could not initialize startup loggers");
		const auto verifyLevels = [&] {
			const auto global = scenario == "global-and-named" ? LogLevel::Info : LogLevel::Warn;
			const auto graphics = scenario == "global-and-named" || scenario == "named" ? LogLevel::Debug : global;
			require(logging::getGlobalLevel() == global && logging::getLoggerLevel("engine") == global &&
					logging::getLoggerLevel("graphics") == graphics && logging::getLoggerLevel("resource") == global,
					"Requested level and environment override precedence");
		};
		verifyLevels();
		const std::weak_ptr<spdlog::logger> engine = logging::gEngineLogger;
		const std::weak_ptr<spdlog::logger> graphics = logging::gGraphicsLogger;
		const std::weak_ptr<spdlog::logger> resource = logging::gResourceLogger;
		require(engine.lock() == spdlog::get("engine") && graphics.lock() == spdlog::get("graphics") &&
				resource.lock() == spdlog::get("resource"), "The registry and macros must use the same loggers");
		LOG_ERROR(logging::gEngineLogger, "Logging fixture engine");
		require(logging::init(logDirectory / "unused", LogLevel::Off), "Repeated init must succeed");
		require(!std::filesystem::exists(logDirectory / "unused"), "Repeated init must preserve file destinations");
		require(engine.lock() == logging::gEngineLogger && graphics.lock() == logging::gGraphicsLogger &&
				resource.lock() == logging::gResourceLogger, "Repeated init must preserve the startup loggers");
		verifyLevels();
		LOG_WARN(logging::gGraphicsLogger, "Logging fixture graphics");
		LOG_WARN(logging::gResourceLogger, "Logging fixture resource");
		logging::shutdown();
		logging::shutdown();
		require(engine.expired() && graphics.expired() && resource.expired() && !spdlog::get("engine") &&
				!spdlog::get("graphics") && !spdlog::get("resource"), "Shutdown must release and unregister all startup loggers");
		if (scenario == "registration-failure")
		{
			require(logging::init(logDirectory, LogLevel::Error) && logging::getGlobalLevel() == LogLevel::Error &&
					logging::getLoggerLevel("engine") == LogLevel::Error, "Logging must initialize anew after shutdown");
			LOG_ERROR(logging::gEngineLogger, "Logging fixture restarted");
			logging::shutdown();
		}
		std::cout << "Logging fixtures PASS\n";
	}
}

int main(int argc, char** argv)
{
	const std::string_view suite = argc == 3 ? argv[1] : "";
	if (suite != "cpu" && suite != "graphics" && suite != "logging" && suite != "startup" && suite != "admission" && suite != "capture")
	{
		std::cerr << "Usage: CamEngineVerification <cpu|graphics|admission|startup|capture> <repository-root> or logging <scenario>\n";
		return EXIT_FAILURE;
	}

	try
	{
		if (suite == "logging")
			verifyLogging(argv[2]);
		else
		{
			const std::filesystem::path root(argv[2]);
			const auto model = root / "tests/fixtures/triangle.gltf";
			const bool cpu = suite == "cpu";
			require(logging::init(std::filesystem::current_path() / "logs",
								  cpu ? logging::LogLevel::Warn : logging::LogLevel::Info), "Could not initialize fixture loggers");
			if (cpu)
			{
				verifyImageInputs(root);
				verifyCpu(model);
			}
			else
			{
				const auto shaders = std::filesystem::absolute(root / "src/Shaders");
				require(_wputenv_s(L"CAMENGINE_SHADER_DIR", shaders.c_str()) == 0,
						"Point the scene reload at the verification shader root");
				if (suite == "capture")
					verifySceneCapture();
				else if (suite == "startup")
					verifyStartup();
				else if (suite == "admission")
					verifyAdmission(shaders, model);
				else
					verifyGraphics(shaders, model);
			}
		}
	}
	catch (const std::exception& error)
	{
		std::cerr << "Verification failed: " << error.what() << '\n';
		logging::shutdown();
		return EXIT_FAILURE;
	}
	logging::shutdown();
	return EXIT_SUCCESS;
}
