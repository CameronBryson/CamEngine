#include "pch.hpp"
#include "GraphicsManager.hpp"
#include "Engine/Graphics/StartupShaders.hpp"
#include "Engine/Util/AppPaths.hpp"
#include <charconv>
#include <filesystem>
#include <stdexcept>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <functional>
#include <Material.hpp>
#include <Texture.hpp>
#include "Engine/Util/Logging.hpp"
#include <assimp/GltfMaterial.h>

GraphicsManager::~GraphicsManager()
{
	clear();
}

void GraphicsManager::loadResources()
{
	const auto& paths = appPaths();
	if (!loadStartupShaders(paths.shaders))
		throw std::runtime_error(fmt::format("Required shader programs could not be loaded from '{}'", paths.shaders.string()));

	const auto requireModel = [&](const char* name, const char* asset) {
		const auto path = (paths.assets / asset).make_preferred().string();
		std::string reason;
		if (!loadModel(path, name, &reason))
			throw std::runtime_error(fmt::format("Required model '{}' could not be loaded from '{}': {}", name, path, reason));
	};
	requireModel("Helmet", "Helmet/DamagedHelmet.gltf");
	requireModel("Sponza", "Sponza/Sponza.gltf");
	requireModel("Glass", "scene.gltf");

	const auto panorama = (paths.environmentMaps / "newport_loft.hdr").make_preferred().string();
	std::string reason;
	if (!selectEnvironment(panorama, reason))
		throw std::runtime_error(fmt::format("Required environment 'default' could not be baked from '{}': {}", panorama, reason));
}

bool GraphicsManager::loadStartupShaders(const std::filesystem::path& directory)
{
	for (const auto& shader : STARTUP_SHADERS)
	{
		if (!loadShader(shader, directory))
			return false;
	}
	return true;
}

void GraphicsManager::reloadShaders(const std::filesystem::path& directory)
{
	size_t published = 0;
	size_t failed = 0;
	size_t startupOnly = 0;
	for (const auto& shader : STARTUP_SHADERS)
	{
		if (!shader.reloadable)
			++startupOnly;
		else if (loadShader(shader, directory))
			++published;
		else
			++failed;
	}
	LOG_INFO(logging::gResourceLogger, "Shader reload finished: {} published, {} failed, {} startup-only",
			 published, failed, startupOnly);
}

void GraphicsManager::clear()
{
	mShaderMap.clear();
	mTextureMap.clear();
	mMaterialMap.clear();
	mModelMap.clear();
	mEnvironmentMap.clear();
	mActiveEnvironmentPath.clear();
}

bool GraphicsManager::loadShader(const StartupShader& shader, const std::filesystem::path& directory)
{
	const std::string name(shader.name);
	const auto geometry = shader.geometry.empty() ? std::filesystem::path{} : directory / shader.geometry;
	auto candidate = std::make_shared<Shader>(directory / shader.vertex, directory / shader.fragment, geometry);
	if (!candidate->isCompiled())
	{
		const auto previous = mShaderMap.find(name);
		if (previous != mShaderMap.end())
			LOG_WARN(logging::gResourceLogger, "Keeping shader program '{}' (ID: {})", name, previous->second->getID());
		else
			LOG_ERROR(logging::gResourceLogger, "No valid shader program for '{}'", name);
		return false;
	}

	const auto id = candidate->getID();
	mShaderMap.insert_or_assign(name, std::move(candidate));
	LOG_INFO(logging::gResourceLogger, "Published shader program '{}' (ID: {})", name, id);
	return true;
}


std::shared_ptr<Shader> GraphicsManager::getShader(const std::string& name)
{
	auto it = mShaderMap.find(name);
	if (it != mShaderMap.end())
	{
		return it->second;
	}
	else
	{
		LOG_WARN(logging::gResourceLogger, "Shader not found: '{}'", name);
		return nullptr;
	}
}


std::shared_ptr<Texture> GraphicsManager::loadEmbeddedTexture(std::string_view path, const aiScene* scene,
															 EmbeddedTextures* cache)
{
	unsigned int index = 0;
	const char* end = path.data() + path.size();
	const auto [parsedEnd, error] = std::from_chars(path.data() + 1, end, index);
	if (error != std::errc{} || parsedEnd != end)
	{
		LOG_WARN(logging::gResourceLogger, "Invalid embedded texture identifier '{}'", path);
		return nullptr;
	}
	if (!scene || index >= scene->mNumTextures || !scene->mTextures || !scene->mTextures[index])
	{
		LOG_WARN(logging::gResourceLogger, "Embedded texture '{}' does not reference an image in this scene", path);
		return nullptr;
	}
	if (cache)
	{
		const auto entry = cache->find(index);
		if (entry != cache->end())
			return entry->second;
	}

	try
	{
		auto texture = std::make_shared<Texture>(scene->mTextures[index]);
		if (cache)
			cache->emplace(index, texture);
		return texture;
	}
	catch (const std::runtime_error& error)
	{
		LOG_WARN(logging::gResourceLogger, "Embedded texture '{}' rejected: {}", path, error.what());
		return nullptr;
	}
}

std::shared_ptr<Texture> GraphicsManager::loadTexture(const std::string& path, aiTextureType type, const aiScene* scene)
{
	if (path.empty() || path.find('\0') != std::string::npos)
	{
		LOG_WARN(logging::gResourceLogger, "Texture path is empty or contains an embedded NUL");
		return nullptr;
	}
	if (path.front() == '*')
		return loadEmbeddedTexture(path, scene, nullptr);

	std::filesystem::path fsPath(path);
	std::string canonicalPathStr;

	std::error_code ec;
	bool fileExists = std::filesystem::exists(fsPath, ec);
	if (ec)
	{
		LOG_WARN(logging::gResourceLogger, "Error checking existence for '{}': {}. Using original path as key.", path, ec.message());
		canonicalPathStr = path; // Use original path on error
	}
	else if (fileExists)
	{
		std::filesystem::path canonicalPath = std::filesystem::canonical(fsPath, ec);
		if (ec)
		{
			LOG_WARN(logging::gResourceLogger, "Error getting canonical path for '{}': {}. Using original path as key.", path, ec.message());
			canonicalPathStr = path; // Fallback to original path
		}
		else
		{
			canonicalPathStr = canonicalPath.string();
		}
	}
	else
	{
		canonicalPathStr = path;
	}

	const bool srgb = type != aiTextureType_NORMALS
		&& type != aiTextureType_HEIGHT
		&& type != aiTextureType_DISPLACEMENT
		&& type != aiTextureType_METALNESS
		&& type != aiTextureType_DIFFUSE_ROUGHNESS
		&& type != aiTextureType_UNKNOWN
		&& type != aiTextureType_AMBIENT_OCCLUSION
		&& type != aiTextureType_LIGHTMAP;
	const auto uniqueKey = canonicalPathStr + (srgb ? "" : "#linear");

	// Check cache first
	if (auto it = mTextureMap.find(uniqueKey); it != mTextureMap.end())
	{
		return it->second;
	}

	try
	{
		auto texture = std::make_shared<Texture>(canonicalPathStr, srgb);
		mTextureMap.emplace(uniqueKey, texture);
		LOG_INFO(logging::gResourceLogger, "Loaded texture: {}", canonicalPathStr);
		return texture;
	}
	catch (const std::runtime_error& error)
	{
		LOG_WARN(logging::gResourceLogger, "Texture '{}' rejected: {}", canonicalPathStr, error.what());
		return nullptr;
	}
}


std::shared_ptr<Texture> GraphicsManager::getTexture(const std::string& path)
{
	auto it = mTextureMap.find(path);
	if (it != mTextureMap.end())
	{
		return it->second;
	}
	else
	{
		LOG_WARN(logging::gResourceLogger, "Texture not found by path: '{}'", path);
		return nullptr;
	}
}



std::shared_ptr<Material> GraphicsManager::getMaterial(const std::string& name)
{
	auto it = mMaterialMap.find(name);
	if (it != mMaterialMap.end())
	{
		return it->second;
	}
	else
	{
		LOG_WARN(logging::gResourceLogger, "Material not found: '{}'", name);
		return nullptr;
	}
}



std::shared_ptr<Model> GraphicsManager::getModel(const std::string& name)
{
	auto it = mModelMap.find(name);
	if (it != mModelMap.end())
	{
		return it->second;
	}
	else
	{
		LOG_WARN(logging::gResourceLogger, "Model not found: '{}'", name);
		return nullptr;
	}
}

std::shared_ptr<Model> GraphicsManager::loadModel(std::string_view path, std::string name, std::string* failureReason)
{
	const auto reject = [&](std::string_view reason) -> std::shared_ptr<Model> {
		if (failureReason)
			*failureReason = reason;
		else
			LOG_ERROR(logging::gResourceLogger, "Model '{}' from '{}' rejected: {}", name, path, reason);
		return nullptr;
	};
	if (path.empty() || path.find('\0') != std::string_view::npos)
		return reject("Model path is empty or contains an embedded NUL");

	// Check if model already loaded
	auto it = mModelMap.find(name);
	if (it != mModelMap.end())
	{
		LOG_INFO(logging::gResourceLogger, "Model '{}' already loaded. Returning cached version.", name);
		return it->second;
	}

	// Load model using Assimp
	Assimp::Importer importer;
	// Optimize mesh data and structure
	const std::string source(path);
	const aiScene* scene = importer.ReadFile(source.c_str(),
											 aiProcess_Triangulate |           // Ensure models are triangles
											 aiProcess_FlipUVs |               // Flip UVs to match OpenGL convention
											 aiProcess_CalcTangentSpace |      // Calculate tangents and bitangents
											 aiProcess_GenSmoothNormals |      // Generate smooth normals if not present
											 aiProcess_JoinIdenticalVertices | // Optimize vertex count
											 aiProcess_OptimizeMeshes |        // Reduce draw calls by merging meshes
											 aiProcess_RemoveRedundantMaterials | // Remove unused materials
											 aiProcess_ValidateDataStructure | // Validate the imported data
											 aiProcess_EmbedTextures         // Load embedded textures if possible (handled in loadTexture)
	);

	if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
		return reject(fmt::format("Assimp import failed: {}", importer.GetErrorString()));

	// Use std::filesystem for robust path handling
	std::filesystem::path modelPath(path);
	std::string directory = modelPath.parent_path().string();
	if (directory.empty())
	{
		directory = "."; // Use current directory if path has no parent
	}

	// Process the root node recursively
	std::vector<MeshInstance> meshInstances;
	EmbeddedTextures embeddedTextures;
	try
	{
		processNode(scene->mRootNode, scene, directory, glm::mat4(1.0f), meshInstances, embeddedTextures);
	}
	catch (const std::runtime_error& error)
	{
		return reject(error.what());
	}
	if (meshInstances.empty())
		return reject("No drawable triangle meshes");

	auto model = std::make_shared<Model>(std::move(meshInstances));
	model->setName(name);
	mModelMap.emplace(std::move(name), model); // Use emplace and move name

	LOG_INFO(logging::gResourceLogger, "Successfully loaded model '{}' from '{}'", model->getName(), path);
	return model;
}



std::shared_ptr<Mesh> GraphicsManager::processMesh(aiMesh* mesh, const aiScene* scene, const std::string& directory,
												   EmbeddedTextures& embeddedTextures)
{
	if (!mesh || !mesh->HasPositions() || !mesh->HasFaces())
		return nullptr;

	std::vector<Vertex> vertices;
	vertices.reserve(mesh->mNumVertices);
	for (unsigned int i = 0; i < mesh->mNumVertices; i++)
	{
		Vertex vertex{};

		vertex.position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);

		if (mesh->HasNormals())
		{
			vertex.normal = glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
		}
		else
		{
			// Normals will be zero vector due to value initialization
			LOG_TRACE(logging::gResourceLogger, "Mesh '{}' missing normals at vertex {}.", mesh->mName.C_Str(), i);
		}

		if (mesh->HasTextureCoords(0)) // Assumes only one UV channel
		{
			vertex.texture_coordinates = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
		}
		// else: texture_coordinates remains (0.0f, 0.0f)

		if (mesh->HasTangentsAndBitangents())
		{
			vertex.tangent = glm::vec3(mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z);
			vertex.bitangent = glm::vec3(mesh->mBitangents[i].x, mesh->mBitangents[i].y, mesh->mBitangents[i].z);
		}
		// else: tangent/bitangent remain zero vectors

		vertices.push_back(vertex);
	}

	std::vector<unsigned int> indices;
	indices.reserve(mesh->mNumFaces * 3);
	for (unsigned int i = 0; i < mesh->mNumFaces; ++i)
	{
		const auto& face = mesh->mFaces[i];
		if (face.mNumIndices != 3 || !face.mIndices)
			continue;
		const auto* triangle = face.mIndices;
		if (triangle[0] >= mesh->mNumVertices || triangle[1] >= mesh->mNumVertices || triangle[2] >= mesh->mNumVertices)
			continue;
		indices.insert(indices.end(), triangle, triangle + 3);
	}

	if (indices.empty())
		return nullptr;

	std::shared_ptr<Material> material;
	if (scene->HasMaterials() && mesh->mMaterialIndex < scene->mNumMaterials)
	{
		if (aiMaterial* source = scene->mMaterials[mesh->mMaterialIndex])
			material = loadMaterial(source, directory, scene, embeddedTextures);
	}

	auto new_mesh = std::make_shared<Mesh>(std::move(vertices), std::move(indices), material);

	std::string mesh_name = mesh->mName.C_Str();
	if (mesh_name.empty())
	{
		// Generate a placeholder name if Assimp didn't provide one
		mesh_name = "unnamed_mesh_" + std::to_string(reinterpret_cast<uintptr_t>(mesh));
		LOG_TRACE(logging::gResourceLogger, "Assigning generated name to unnamed mesh: {}", mesh_name);
	}
	new_mesh->setName(mesh_name);


	return new_mesh;
}

std::shared_ptr<Material> GraphicsManager::loadMaterial(aiMaterial* mat, const std::string& directory, const aiScene* scene,
													   EmbeddedTextures& embeddedTextures)
{
	ASSERT_LOG(logging::gResourceLogger, mat != nullptr, "Received null aiMaterial pointer in loadMaterial.");
	if (!mat) return nullptr;

	aiString name;
	mat->Get(AI_MATKEY_NAME, name);
	std::string material_name_str = name.C_Str();

	if (material_name_str.empty())
	{
		uintptr_t matPtrVal = reinterpret_cast<uintptr_t>(mat);
		material_name_str = "material_" + std::to_string(matPtrVal);
		LOG_WARN(logging::gResourceLogger, "Material has no name. Generating unique name: {}", material_name_str);
	}

	// Check cache
	if (auto it = mMaterialMap.find(material_name_str); it != mMaterialMap.end())
	{
		return it->second;
	}

	auto material = std::make_shared<Material>();
	material->setName(material_name_str); // Set name early

	aiColor4D color;
	float float_val;

	if (aiGetMaterialColor(mat, AI_MATKEY_BASE_COLOR, &color) == AI_SUCCESS)
	{
		material->setAlbedo(glm::vec4(color.r, color.g, color.b, color.a));
	} // Fallback to legacy diffuse
	else if (aiGetMaterialColor(mat, AI_MATKEY_COLOR_DIFFUSE, &color) == AI_SUCCESS)
	{
		material->setAlbedo(glm::vec4(color.r, color.g, color.b, color.a));
		LOG_INFO(logging::gResourceLogger, "Using legacy diffuse color for albedo in material '{}'", material_name_str);
	}
	else
	{
		material->setAlbedo(glm::vec4(1.0f)); // Default albedo
	}

	// Metallic factor (PBR)
	if (aiGetMaterialFloat(mat, AI_MATKEY_METALLIC_FACTOR, &float_val) == AI_SUCCESS)
	{
		material->setMetallic(float_val);
	}
	else
	{
		material->setMetallic(0.0f); // Default metallic
	}

	// Roughness factor (PBR)
	if (aiGetMaterialFloat(mat, AI_MATKEY_ROUGHNESS_FACTOR, &float_val) == AI_SUCCESS)
	{
		material->setRoughness(float_val);
	}
	else
	{
		material->setRoughness(0.5f); // Default roughness
	}

	// Opacity (Common)
	if (aiGetMaterialFloat(mat, AI_MATKEY_OPACITY, &float_val) == AI_SUCCESS)
	{
		material->setOpacity(float_val);
		// Update albedo alpha if opacity differs from base color alpha
		if (material->getAlbedo().a != float_val)
		{
			glm::vec4 currentAlbedo = material->getAlbedo();
			material->setAlbedo(glm::vec4(currentAlbedo.r, currentAlbedo.g, currentAlbedo.b, float_val));
			LOG_TRACE(logging::gResourceLogger, "Updating material '{}' albedo alpha based on opacity property.", material_name_str);
		}
	}
	else
	{
		// If opacity key isn't present, assume albedo alpha is the intended opacity
		material->setOpacity(material->getAlbedo().a);
	}

	// Emissive properties (Common)
	if (aiGetMaterialColor(mat, AI_MATKEY_COLOR_EMISSIVE, &color) == AI_SUCCESS)
	{
		material->setEmissiveColor(glm::vec3(color.r, color.g, color.b));
	}
	else
	{
		material->setEmissiveColor(glm::vec3(0.0f)); // Default emissive color
	}

	if (aiGetMaterialFloat(mat, AI_MATKEY_EMISSIVE_INTENSITY, &float_val) == AI_SUCCESS)
	{
		material->setEmissiveIntensity(float_val);
	}
	else
	{
		material->setEmissiveIntensity(material->getEmissiveColor() == glm::vec3(0.0f) ? 0.0f : 1.0f); // Default intensity (1.0 if color is set, else 0.0)
	}

	// Reflectivity (Legacy, less common in PBR)
	if (aiGetMaterialFloat(mat, AI_MATKEY_REFLECTIVITY, &float_val) == AI_SUCCESS)
	{
		material->setReflectivity(float_val);
	}
	else
	{
		material->setReflectivity(0.0f); // Default reflectivity
	}

	auto loadTextureType = [&](aiTextureType texType) -> std::shared_ptr<Texture>
		{
			auto textures = loadMaterialTextures(mat, texType, directory, scene, embeddedTextures);
			if (!textures.empty())
			{
				if (textures.size() > 1)
				{
					// Cast texType to int for logging
					LOG_WARN(logging::gResourceLogger, "Material '{}' has multiple textures of type {}. Using the first one.", material_name_str, static_cast<int>(texType));
				}
				return textures[0]; // Return first loaded texture of this type
			}
			return nullptr;
		};

	// Albedo/Base Color Texture
	material->setAlbedoTexture(loadTextureType(aiTextureType_BASE_COLOR));
	if (!material->getAlbedoTexture())
	{ // Fallback to Diffuse
		material->setAlbedoTexture(loadTextureType(aiTextureType_DIFFUSE));
		if (material->getAlbedoTexture())
		{
			LOG_INFO(logging::gResourceLogger, "Using legacy diffuse texture for albedo in material '{}'", material_name_str);
		}
	}

	// Normal Map Texture
	material->setNormalTexture(loadTextureType(aiTextureType_NORMALS));
	if (!material->getNormalTexture())
	{ // Fallback to Height Map (some exporters use this)
		material->setNormalTexture(loadTextureType(aiTextureType_HEIGHT));
		if (material->getNormalTexture())
		{
			LOG_INFO(logging::gResourceLogger, "Using height texture as normal map in material '{}'", material_name_str);
		}
	}



	// AO Texture (Check standard AO then Lightmap as fallback common in glTF)
	material->setAOTexture(loadTextureType(aiTextureType_AMBIENT_OCCLUSION));
	if (!material->getAOTexture())
	{
		material->setAOTexture(loadTextureType(aiTextureType_LIGHTMAP));
		if (material->getAOTexture())
		{
			LOG_INFO(logging::gResourceLogger, "Using lightmap texture as AO map in material '{}'", material_name_str);
		}
	}

	// Emissive Texture
	material->setEmissiveTexture(loadTextureType(aiTextureType_EMISSIVE));
	if (!material->getEmissiveTexture())
	{ // Fallback
		material->setEmissiveTexture(loadTextureType(aiTextureType_EMISSION_COLOR));
	}



	material->setMetalRoughTexture(loadTextureType(aiTextureType_UNKNOWN));


	// glTF stores roughness in G and metallic in B of one texture. Assimp reports
	// that image as both maps. Sampling R from it makes foliage a mirror.
	if (!material->getMetalRoughTexture())
	{
		auto metallic = loadTextureType(aiTextureType_METALNESS);
		auto roughness = loadTextureType(aiTextureType_DIFFUSE_ROUGHNESS);
		if (metallic && roughness && metallic->getTextureID() == roughness->getTextureID())
			material->setMetalRoughTexture(metallic);
		else
		{
			if (metallic)
				material->setMetallicTexture(metallic);
			if (roughness)
				material->setRoughnessTexture(roughness);
		}
	}



	aiString alphaModeName;
	Material::AlphaMode alphaMode = Material::AlphaMode::Opaque;
	if (aiGetMaterialString(mat, AI_MATKEY_GLTF_ALPHAMODE, &alphaModeName) == AI_SUCCESS)
	{
		const std::string mode = alphaModeName.C_Str();
		if (mode == "BLEND")
			alphaMode = Material::AlphaMode::Blend;
		else if (mode == "MASK")
			alphaMode = Material::AlphaMode::Mask;
	}
	else if (material->getOpacity() < 0.999f || material->getOpacityTexture())
		alphaMode = Material::AlphaMode::Blend;
	else if (const auto albedoTex = material->getAlbedoTexture(); albedoTex && albedoTex->hasAlpha())
		alphaMode = Material::AlphaMode::Mask;

	float alphaCutoff = 0.5f;
	aiGetMaterialFloat(mat, AI_MATKEY_GLTF_ALPHACUTOFF, &alphaCutoff);
	material->setAlphaMode(alphaMode);
	material->setAlphaCutoff(alphaCutoff);

	// glTF stores doubleSided as a raw bool, so the integer getter never sees it.
	const aiMaterialProperty* twoSidedProp = nullptr;
	if (aiGetMaterialProperty(mat, AI_MATKEY_TWOSIDED, &twoSidedProp) == AI_SUCCESS
		&& twoSidedProp && twoSidedProp->mData && twoSidedProp->mDataLength > 0)
	{
		bool sided = false;
		if (twoSidedProp->mType == aiPTI_Integer && twoSidedProp->mDataLength >= sizeof(int))
			sided = *reinterpret_cast<const int*>(twoSidedProp->mData) != 0;
		else
			sided = static_cast<unsigned char>(twoSidedProp->mData[0]) != 0;
		material->setTwoSided(sided);
	}

	// Store in material map
	mMaterialMap.emplace(material_name_str, material); // Use the original string key

	return material;
}



std::vector<std::shared_ptr<Texture>> GraphicsManager::loadMaterialTextures(
	const aiMaterial* mat,
	aiTextureType type,
	const std::string& directory,
	const aiScene* scene,
	EmbeddedTextures& embeddedTextures)
{
	std::vector<std::shared_ptr<Texture>> textures;
	unsigned int textureCount = mat->GetTextureCount(type);
	if (textureCount == 0) return textures; // Early exit if no textures of this type

	textures.reserve(textureCount);

	for (unsigned int i = 0; i < textureCount; i++)
	{
		aiString ai_path;
		// Get texture path/embedded ID
		if (mat->GetTexture(type, i, &ai_path) != AI_SUCCESS)
		{
			// Cast type to int for logging
			LOG_WARN(logging::gResourceLogger, "Failed to get texture path for type {} at index {} in material '{}'", static_cast<int>(type), i, mat->GetName().C_Str());
			continue; // Skip this texture
		}

		std::string texture_path_str = ai_path.C_Str();
		std::string full_path_or_key;

		if ((!texture_path_str.empty() && texture_path_str[0] == '*'))
		{
			// Embedded texture: Pass the "*" identifier directly to loadTexture
			full_path_or_key = texture_path_str;
		}
		else
		{
			// External texture: Construct full path relative to model directory
			try
			{
				std::filesystem::path dirPath(directory);
				std::filesystem::path texPath(texture_path_str);
				std::filesystem::path combinedPath;

				if (texPath.is_absolute())
				{
					combinedPath = texPath;
				}
				else
				{
					// Handle potential ..\\.. paths by normalizing
					combinedPath = (dirPath / texPath).lexically_normal();
				}
				// Use the normalized path string
				full_path_or_key = combinedPath.string();
			}
			catch (const std::exception& e)
			{
				LOG_ERROR(logging::gResourceLogger, "Filesystem error processing texture path '{}' in directory '{}': {}", texture_path_str, directory, e.what());
				continue; // Skip this texture on path error
			}
		}

		// Use the central loadTexture function (handles caching, embedded/external logic)

		if (auto texture = full_path_or_key.starts_with('*')
			? loadEmbeddedTexture(full_path_or_key, scene, &embeddedTextures)
			: loadTexture(full_path_or_key, type))
		{
			if (type == aiTextureType_NORMALS || type == aiTextureType_HEIGHT || type == aiTextureType_DISPLACEMENT)
			{
				texture->setNormalSamplerParameters();
			}
			textures.push_back(texture);
		}
		else
		{
			// loadTexture already logs errors, but add context
			// Cast type to int for logging
			LOG_WARN(logging::gResourceLogger, "Failed attempt to load/retrieve texture (type {}, index {}) with path/key: '{}' for material '{}'", static_cast<int>(type), i, full_path_or_key, mat->GetName().C_Str());
		}
	}
	return textures;
}

std::shared_ptr<EnvironmentMap> GraphicsManager::loadEnvironmentMap(std::string name, std::string_view hdrPath,
                                                                    const std::shared_ptr<Shader>&
                                                                    equirectangularToCubemapShader, const std::shared_ptr<Shader>
                                                                    & irradianceShader, const std::shared_ptr<Shader>&
                                                                    prefilterShader, const std::shared_ptr<Shader>&
                                                                    brdfShader, std::string* failureReason)
{
	auto it = mEnvironmentMap.find(name);
	if (it != mEnvironmentMap.end())
	{
		LOG_INFO(logging::gResourceLogger, "Environment map '{}' already loaded. Returning cached version.", name);
		return it->second;
	}

	try
	{
		auto environmentMap = std::make_shared<EnvironmentMap>(hdrPath, equirectangularToCubemapShader,
															  irradianceShader, prefilterShader, brdfShader);
		mEnvironmentMap.emplace(name, environmentMap);
		LOG_INFO(logging::gResourceLogger, "Successfully loaded environment map '{}' from '{}'", name, hdrPath);
		return environmentMap;
	}
	catch (const std::runtime_error& error)
	{
		if (failureReason)
			*failureReason = error.what();
		else
			LOG_ERROR(logging::gResourceLogger, "Environment '{}' from '{}' rejected: {}", name, hdrPath, error.what());
		return nullptr;
	}
}


bool GraphicsManager::selectEnvironment(const std::filesystem::path& panorama, std::string& failureReason)
{
	failureReason.clear();
	const auto path = panorama.string();
	const bool initialLoad = mActiveEnvironmentPath.empty();
	auto environment = loadEnvironmentMap(initialLoad ? "default" : path, path, getShader("equirectangularToCubemap"),
											getShader("irradiance"), getShader("prefilter"), getShader("brdf"), &failureReason);
	if (!environment)
		return false;

	// Keep the startup bake cached by path when the renderer's default alias changes.
	if (initialLoad)
		mEnvironmentMap[path] = std::move(environment);
	else
		mEnvironmentMap["default"] = std::move(environment);
	mActiveEnvironmentPath = panorama;
	return true;
}

std::shared_ptr<EnvironmentMap> GraphicsManager::getEnvironmentMap(const std::string& name)
{
	auto it = mEnvironmentMap.find(name);
	if (it != mEnvironmentMap.end())
	{
		return it->second;
	}
	else
	{
		LOG_WARN(logging::gResourceLogger, "EnvironmentMap not found: '{}'", name);
		return nullptr;
	}
}

void GraphicsManager::processNode(const aiNode* node, const aiScene* scene, const std::string& directory, const glm::mat4& parentTransform, std::vector<MeshInstance>& meshInstances, EmbeddedTextures& embeddedTextures)
{
	ASSERT_LOG(logging::gResourceLogger, node != nullptr, "Received null aiNode pointer in processNode.");
	ASSERT_LOG(logging::gResourceLogger, scene != nullptr, "Received null aiScene pointer in processNode.");
	if (!node || !scene) return; // Defensive return after assert

	glm::mat4 nodeTransform = parentTransform * aiMatrixToGlm(node->mTransformation);

	for (unsigned int i = 0; i < node->mNumMeshes; i++)
	{
		unsigned int meshIndex = node->mMeshes[i];
		// Validate mesh index
		if (meshIndex >= scene->mNumMeshes)
		{
			LOG_ERROR(logging::gResourceLogger, "Node '{}' contains invalid mesh index: {}. Scene mesh count: {}. Skipping mesh.", node->mName.C_Str(), meshIndex, scene->mNumMeshes);
			continue;
		}

		aiMesh* ai_mesh = scene->mMeshes[meshIndex];
		if (auto mesh = processMesh(ai_mesh, scene, directory, embeddedTextures))
		{
			meshInstances.emplace_back(mesh, nodeTransform); // Use emplace_back with constructor
		}
		else
		{
			LOG_WARN(logging::gResourceLogger, "Failed to process mesh at index {} referenced by node '{}'. Skipping mesh instance.", meshIndex, node->mName.C_Str());
		}
	}

	// Recursively process children
	for (unsigned int i = 0; i < node->mNumChildren; i++)
	{
		// Pass current node's combined transform to children
		processNode(node->mChildren[i], scene, directory, nodeTransform, meshInstances, embeddedTextures);
	}
}

glm::mat4 GraphicsManager::aiMatrixToGlm(const aiMatrix4x4& aiMat)
{
	glm::mat4 mat;
	// aiMatrix4x4 is row-major, glm::mat4 is column-major.
	// Transpose during conversion.
	mat[0][0] = aiMat.a1; mat[1][0] = aiMat.a2; mat[2][0] = aiMat.a3; mat[3][0] = aiMat.a4;
	mat[0][1] = aiMat.b1; mat[1][1] = aiMat.b2; mat[2][1] = aiMat.b3; mat[3][1] = aiMat.b4;
	mat[0][2] = aiMat.c1; mat[1][2] = aiMat.c2; mat[2][2] = aiMat.c3; mat[3][2] = aiMat.c4;
	mat[0][3] = aiMat.d1; mat[1][3] = aiMat.d2; mat[2][3] = aiMat.d3; mat[3][3] = aiMat.d4;
	return mat;
}
