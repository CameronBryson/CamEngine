#pragma once
#include <string>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>
#include <Shader.hpp>
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>

class Texture;
class Shader;

class Material
{
public:
	enum class AlphaMode
	{
		Opaque,
		Mask,
		Blend
	};

	Material();
	void bind(const Shader& shader) const;
	void unbind() const;

	void setShader(std::shared_ptr<Shader> shader) { this->mShader = std::move(shader); }
	std::shared_ptr<Shader> getShader() const { return mShader; }

	void setName(const std::string_view name) { mName = name; }
	const std::string& getName() const { return mName; }

	void setAlbedo(const glm::vec4& color) { mAlbedo = color; }
	glm::vec4 getAlbedo() const { return mAlbedo; }
	void setOpacity(const float value) { mOpacity = value; }
	float getOpacity() const { return mOpacity; }

	void setAlphaMode(const AlphaMode mode) { mAlphaMode = mode; }
	AlphaMode getAlphaMode() const { return mAlphaMode; }
	void setAlphaCutoff(const float cutoff) { mAlphaCutoff = cutoff; }
	float getAlphaCutoff() const { return mAlphaCutoff; }
	void setTwoSided(const bool enabled) { mTwoSided = enabled; }
	bool isTwoSided() const { return mTwoSided; }

	void setMetallic(const float value) { mMetallic = value; }
	float getMetallic() const { return mMetallic; }
	void setRoughness(const float value) { mRoughness = value; }
	float getRoughness() const { return mRoughness; }

	void setEmissiveColor(const glm::vec3& color) { mEmissiveColor = color; }
	glm::vec3 getEmissiveColor() const { return mEmissiveColor; }
	void setEmissiveIntensity(const float value) { mEmissiveIntensity = value; }
	float getEmissiveIntensity() const { return mEmissiveIntensity; }


	void setReflectivity(const float value) { mReflectivity = value; }
	float getReflectivity() const { return mReflectivity; }

	void setAlbedoTexture(std::shared_ptr<Texture> texture) { mAlbedoTexture = std::move(texture); }
	std::shared_ptr<Texture> getAlbedoTexture() const { return mAlbedoTexture; }
	void setNormalTexture(std::shared_ptr<Texture> texture) { mNormalTexture = std::move(texture); }
	std::shared_ptr<Texture> getNormalTexture() const { return mNormalTexture; }
	void setMetallicTexture(std::shared_ptr<Texture> texture) { mMetallicTexture = std::move(texture); }
	std::shared_ptr<Texture> getMetallicTexture() const { return mMetallicTexture; }
	void setRoughnessTexture(std::shared_ptr<Texture> texture) { mRoughnessTexture = std::move(texture); }
	std::shared_ptr<Texture> getRoughnessTexture() const { return mRoughnessTexture; }
	void setAOTexture(std::shared_ptr<Texture> texture) { mAOTexture = std::move(texture); }
	std::shared_ptr<Texture> getAOTexture() const { return mAOTexture; }
	void setEmissiveTexture(std::shared_ptr<Texture> texture) { mEmissiveTexture = std::move(texture); }
	std::shared_ptr<Texture> getEmissiveTexture() const { return mEmissiveTexture; }
	void setMetalRoughTexture(std::shared_ptr<Texture> texture) { mMetalRoughTexture = std::move(texture); }
	std::shared_ptr<Texture> getMetalRoughTexture() const { return mMetalRoughTexture; }
	void setOpacityTexture(std::shared_ptr<Texture> texture) { mOpacityTexture = std::move(texture); }
	std::shared_ptr<Texture> getOpacityTexture() const { return mOpacityTexture; }

private:
	glm::vec4 mAlbedo = glm::vec4(0.8f, 0.8f, 0.8f, 1.0f);
	float mOpacity = 1.0f;
	AlphaMode mAlphaMode = AlphaMode::Opaque;
	float mAlphaCutoff = 0.5f;
	bool mTwoSided = false;
	float mMetallic = 0.0f;
	float mRoughness = 0.5f;
	glm::vec3 mEmissiveColor = glm::vec3(0.0f);
	float mEmissiveIntensity = 0.0f;
	float mReflectivity = 0.2f;
	std::string mName;

	std::shared_ptr<Texture> mAlbedoTexture = nullptr;
	std::shared_ptr<Texture> mNormalTexture = nullptr;
	std::shared_ptr<Texture> mMetallicTexture = nullptr;
	std::shared_ptr<Texture> mRoughnessTexture = nullptr;
	std::shared_ptr<Texture> mAOTexture = nullptr;
	std::shared_ptr<Texture> mEmissiveTexture = nullptr;
	std::shared_ptr<Texture> mMetalRoughTexture = nullptr;
	std::shared_ptr<Texture> mOpacityTexture = nullptr;
	std::shared_ptr<Shader> mShader = nullptr;
};



