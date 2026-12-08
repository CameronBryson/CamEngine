#include "pch.hpp"
#include "Material.hpp"

#include "Shader.hpp"
#include "Texture.hpp"
#include "TextureSlots.hpp"
#include "OpenGLUtil.hpp"
#include "Engine/Util/Logging.hpp"



Material::Material()
{
	// Optionally log creation
	// LOG_TRACE(logging::gGraphicsLogger, "Material created.");
}

// Destructor (implicit default is fine)
// Material::~Material() {
//     LOG_TRACE(logging::gGraphicsLogger, "Destroying Material '{}'.", mName);
// }

void Material::bind(const Shader& shader) const
{
	LOG_TRACE(logging::gGraphicsLogger, "Binding Material '{}'.", mName);
	shader.use();
	// unbind(); // Consider if unbinding everything here first is necessary or efficient.
			 // It might be better to only unbind specific slots if textures change.

	// Base Properties
	shader.setVec4("material.albedo", mAlbedo);
	shader.setFloat("material.opacity", mOpacity);

	// PBR Properties
	shader.setFloat("material.metallic", mMetallic);
	shader.setFloat("material.roughness", mRoughness);

	// Emission Properties
	shader.setVec3("material.emissiveColor", mEmissiveColor);
	shader.setFloat("material.emissiveIntensity", mEmissiveIntensity);

	// Forward lighting does not declare this uniform. Setting it logs a missing-uniform warning.
	if (glGetUniformLocation(shader.getID(), "material.reflectivity") != -1)
		shader.setFloat("material.reflectivity", mReflectivity);

	shader.setBool("material.alphaMask", mAlphaMode == AlphaMode::Mask);
	shader.setFloat("material.alphaCutoff", mAlphaCutoff);
	shader.setBool("material.twoSided", mTwoSided);

	// Opacity uses unit 7. MaterialSlots::OPACITY is 8 and is not what the shaders sample.
	struct MapBinding
	{
		const std::shared_ptr<Texture>& texture;
		const char* samplerName;
		const char* flagName;
		int slot;
	};
	const MapBinding maps[] = {
		{ mAlbedoTexture, "albedoMap", "material.hasAlbedoMap", MaterialSlots::ALBEDO },
		{ mNormalTexture, "normalMap", "material.hasNormalMap", MaterialSlots::NORMAL },
		{ mMetallicTexture, "metallicMap", "material.hasMetallicMap", MaterialSlots::METALLIC },
		{ mRoughnessTexture, "roughnessMap", "material.hasRoughnessMap", MaterialSlots::ROUGHNESS },
		{ mAOTexture, "AOMap", "material.hasAOMap", MaterialSlots::AO },
		{ mEmissiveTexture, "emissiveMap", "material.hasEmissiveMap", MaterialSlots::EMISSIVE },
		{ mMetalRoughTexture, "metalRoughMap", "material.hasMetalRoughMap", MaterialSlots::METALROUGH },
		{ mOpacityTexture, "opacityMap", "material.hasOpacityMap", MaterialSlots::DISPLACEMENT },
	};

	for (const MapBinding& map : maps)
		shader.setInt(map.flagName, map.texture ? 1 : 0);

	for (const MapBinding& map : maps)
	{
		const GLuint textureId = map.texture ? map.texture->getTextureID() : 0;
		GL_CHECK(glBindTextureUnit(static_cast<GLuint>(map.slot), textureId));
	}

	// Sampler units last, so a flag write cannot leave the albedo sampler on the normal map.
	for (const MapBinding& map : maps)
	{
		if (glGetUniformLocation(shader.getID(), map.samplerName) != -1)
			shader.setInt(map.samplerName, map.slot);
	}
}

void Material::unbind() const
{
	LOG_TRACE(logging::gGraphicsLogger, "Unbinding Material '{}'.", mName);

	int currentTextureUnit = MaterialSlots::ALBEDO;

	// Define the textures in the order they were bound
	const std::vector<std::shared_ptr<Texture>> textures = {
		mAlbedoTexture, mNormalTexture, mMetallicTexture, mRoughnessTexture,
		mAOTexture, mEmissiveTexture, mMetalRoughTexture, mOpacityTexture
	};

	// Unbind textures if they exist
	for (const auto& tex : textures)
	{
		if (tex)
		{
			// LOG_TRACE(logging::gGraphicsLogger, "Material '{}': Unbinding texture '{}' from slot {}", mName, tex->getName(), currentTextureUnit); // Requires Texture::getName()
			tex->unbind(currentTextureUnit);
		}
		currentTextureUnit++;
	}

	// Reset active texture unit to default
	GL_CHECK(glActiveTexture(GL_TEXTURE0));
}


