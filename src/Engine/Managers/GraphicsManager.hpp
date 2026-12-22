#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>

#include <string_view>

#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"

#include "Vertex.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "Mesh.hpp"
#include "Material.hpp"
#include "Model.hpp"
#include "EnvironmentMap.hpp"
struct StartupShader;

class GraphicsManager
{
public:
	GraphicsManager() = default;
	~GraphicsManager();

	void loadResources();

	// Shader management
	bool loadStartupShaders(const std::filesystem::path& directory);
	void reloadShaders(const std::filesystem::path& directory);
	std::shared_ptr<Shader> getShader(const std::string& name);

	// Texture management
	std::shared_ptr<Texture> loadTexture(const std::string& path, aiTextureType type, const aiScene* scene = nullptr);
	std::shared_ptr<Texture> getTexture(const std::string& path);

	// Material management
	std::shared_ptr<Material> getMaterial(const std::string& name);

	// Model and Scene management
	std::shared_ptr<Model> getModel(const std::string& name);
	std::shared_ptr<Model> loadModel(std::string_view path, std::string name, std::string* failureReason = nullptr);



	std::shared_ptr<EnvironmentMap> loadEnvironmentMap(std::string name, std::string_view hdrPath, const std::shared_ptr<Shader>
	                                                   & equirectangularToCubemapShader, const std::shared_ptr<Shader>&
	                                                   irradianceShader, const std::shared_ptr<Shader>& prefilterShader,
	                                                   const std::shared_ptr<Shader>& brdfShader, std::string* failureReason = nullptr);
	std::shared_ptr<EnvironmentMap> getEnvironmentMap(const std::string& name);
	bool selectEnvironment(const std::filesystem::path& panorama, std::string& failureReason);
	const std::filesystem::path& activeEnvironmentPath() const { return mActiveEnvironmentPath; }


	// Resource cleanup
	void clear();

private:
	using EmbeddedTextures = std::unordered_map<unsigned int, std::shared_ptr<Texture>>;
	static std::shared_ptr<Texture> loadEmbeddedTexture(std::string_view path, const aiScene* scene,
													   EmbeddedTextures* cache);
	bool loadShader(const StartupShader& shader, const std::filesystem::path& directory);

	// Resource maps
	std::unordered_map<std::string, std::shared_ptr<Shader>> mShaderMap;
	std::unordered_map<std::string, std::shared_ptr<Texture>> mTextureMap;
	std::unordered_map<std::string, std::shared_ptr<Material>> mMaterialMap;
	std::unordered_map<std::string, std::shared_ptr<Model>> mModelMap;
	std::unordered_map<std::string, std::shared_ptr<EnvironmentMap>> mEnvironmentMap;
	std::filesystem::path mActiveEnvironmentPath;


	std::shared_ptr<Mesh> processMesh(aiMesh* mesh, const aiScene* scene, const std::string& directory, EmbeddedTextures& embeddedTextures);
	std::shared_ptr<Material> loadMaterial(aiMaterial* mat, const std::string& directory, const aiScene* scene, EmbeddedTextures& embeddedTextures);
	std::vector<std::shared_ptr<Texture>> loadMaterialTextures(const aiMaterial* mat, aiTextureType type, const std::string& directory, const aiScene* scene, EmbeddedTextures& embeddedTextures);
	void processNode(const aiNode* node, const aiScene* scene, const std::string& directory, const glm::mat4& parentTransform, std::vector<MeshInstance>& meshInstances, EmbeddedTextures& embeddedTextures);
	static glm::mat4 aiMatrixToGlm(const aiMatrix4x4& aiMat);
};
