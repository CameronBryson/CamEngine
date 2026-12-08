#include "pch.hpp"
#include "Verification.hpp"

#include "Engine/Scenes/BaseScene.hpp"
#include "Engine/Util/Logging.hpp"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <cstdlib>

namespace
{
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
		expectBaselineFailure("CE-RUN-008", logging::getLoggerLevel("engine") == LogLevel::Info &&
							  logging::getLoggerLevel("graphics") == LogLevel::Info &&
							  logging::getLoggerLevel("resource") == LogLevel::Info,
							  "registered loggers stay at Info after init(Warn)");
		logging::setGlobalLevel(LogLevel::Trace);
		require(logging::getLoggerLevel("engine") == LogLevel::Trace, "Runtime Trace level");
		LOG_TRACE(logging::gEngineLogger, "Verification Trace visible");
		logging::setGlobalLevel(LogLevel::Warn);
		LOG_TRACE(logging::gEngineLogger, "Verification Trace filtered");
		std::cout << "CPU fixtures PASS\n";
	}
}

int main(int argc, char** argv)
{
	if (argc != 3 || (std::string_view(argv[1]) != "cpu" && std::string_view(argv[1]) != "graphics"))
	{
		std::cerr << "Usage: CamEngineVerification <cpu|graphics> <repository-root>\n";
		return EXIT_FAILURE;
	}

	const std::filesystem::path root(argv[2]);
	const auto model = root / "tests/fixtures/triangle.gltf";
	const bool cpu = std::string_view(argv[1]) == "cpu";
	logging::init(cpu ? logging::LogLevel::Warn : logging::LogLevel::Info);
	try
	{
		require(logging::gEngineLogger && logging::gGraphicsLogger && logging::gResourceLogger,
				"Could not initialize fixture loggers");
		if (cpu)
			verifyCpu(model);
		else
			verifyGraphics(root / "src", model);
	}
	catch (const std::exception& error)
	{
		std::cerr << "Verification failed: " << error.what() << '\n';
		return EXIT_FAILURE;
	}
	logging::shutdown();
	return EXIT_SUCCESS;
}
