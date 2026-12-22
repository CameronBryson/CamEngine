#include "pch.hpp"
#include "EnvironmentMap.hpp"
#include "BakeProgram.hpp"

#include "Texture.hpp"
#include "Shader.hpp"
#include "TextureSlots.hpp"
#include "OpenGLUtil.hpp"
#include "FrameBuffer.hpp"
#include "Engine/Util/Logging.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>
#include <cmath>
#include <memory>

namespace
{
	// Constants for generated map resolutions and mip levels
	constexpr unsigned int IRRADIANCE_MAP_SIZE = 32;
	constexpr unsigned int PREFILTER_MAP_SIZE = 128;
	constexpr unsigned int PREFILTER_MAX_MIP_LEVELS = 5;
	constexpr unsigned int BRDF_LUT_SIZE = 512;
	class BakeState
	{
	public:
		BakeState()
		{
			glGetIntegerv(GL_VIEWPORT, mViewport);
			glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &mDrawFramebuffer);
			glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &mReadFramebuffer);
			glGetIntegerv(GL_CURRENT_PROGRAM, &mProgram);
			// Runtime bakes draw the cube from inside, after scene culling was enabled.
			mCullEnabled = glIsEnabled(GL_CULL_FACE);
			glDisable(GL_CULL_FACE);
		}

		~BakeState()
		{
			if (mCullEnabled)
				glEnable(GL_CULL_FACE);
			glUseProgram(mProgram);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mDrawFramebuffer);
			glBindFramebuffer(GL_READ_FRAMEBUFFER, mReadFramebuffer);
			glViewport(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);
		}

	private:
		GLint mViewport[4]{};
		GLint mDrawFramebuffer = 0;
		GLint mReadFramebuffer = 0;
		GLint mProgram = 0;
		GLboolean mCullEnabled = GL_FALSE;
	};
} // anonymous namespace

// Static view matrices for cubemap faces (constant for all cubemap operations)
static const glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.f, 0.1f, 10.f);
static const glm::mat4 captureViews[] =
{
	// +X face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(1.0f,  0.0f,  0.0f),  glm::vec3(0.0f, -1.0f,  0.0f)),
	// -X face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(-1.0f,  0.0f,  0.0f),  glm::vec3(0.0f, -1.0f,  0.0f)),
	// +Y face (Top)
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  1.0f,  0.0f),  glm::vec3(0.0f,  0.0f,  1.0f)),
	// -Y face (Bottom)
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f, -1.0f,  0.0f),  glm::vec3(0.0f,  0.0f, -1.0f)),
	// +Z face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  0.0f,  1.0f),  glm::vec3(0.0f, -1.0f,  0.0f)),
	// -Z face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  0.0f, -1.0f),  glm::vec3(0.0f, -1.0f,  0.0f))
};


EnvironmentMap::EnvironmentMap(std::string_view hdrPath,
                               const std::shared_ptr<Shader>& equirectangularToCubemapShader,
							   const std::shared_ptr<Shader>& irradianceShader,
							   const std::shared_ptr<Shader>& prefilterShader,
							   const std::shared_ptr<Shader>& brdfShader)
{
	LOG_INFO(logging::gGraphicsLogger, "Creating EnvironmentMap from HDR: {}", hdrPath);
	const auto requireShader = [](const std::shared_ptr<Shader>& shader, const char* stage) {
		if (!shader || !shader->getID())
			throw std::runtime_error(fmt::format("{} requires a linked shader", stage));
	};
	requireShader(equirectangularToCubemapShader, "Panorama conversion");
	requireShader(irradianceShader, "Irradiance bake");
	requireShader(prefilterShader, "Prefilter bake");
	requireShader(brdfShader, "BRDF bake");

	const BakeState restoreState;
	mSkyboxCubemap = std::make_unique<Texture>(hdrPath, equirectangularToCubemapShader);
	generateIrradianceMap(irradianceShader);
	generatePrefilterMap(prefilterShader);
	generateBRDFLUT(brdfShader);
}

EnvironmentMap::~EnvironmentMap() = default;

bool EnvironmentMap::isLoaded() const
{
	return mSkyboxCubemap && mSkyboxCubemap->isLoaded() &&
		mIrradianceCubemap && mIrradianceCubemap->isLoaded() &&
		mPrefilterCubemap && mPrefilterCubemap->isLoaded() &&
		mBRDFLUT && mBRDFLUT->isLoaded();
}

void EnvironmentMap::generateIrradianceMap(const std::shared_ptr<Shader>& irradianceShader)
{
	LOG_DEBUG(logging::gGraphicsLogger, "Generating Irradiance Map ({}x{})...", IRRADIANCE_MAP_SIZE, IRRADIANCE_MAP_SIZE);

	mIrradianceCubemap = std::make_unique<Texture>(Texture::createEmptyCubemap(IRRADIANCE_MAP_SIZE, Texture::Format::RGB16F));
	const auto irradianceCubemapID = mIrradianceCubemap->getTextureID();

	// Create framebuffer for irradiance map rendering
	auto fbo = std::make_unique<FrameBuffer>(
		IRRADIANCE_MAP_SIZE,
		IRRADIANCE_MAP_SIZE,
		std::vector<FrameBufferAttachmentSpecification>{
		FrameBufferAttachmentSpecification(FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA16F, "IrradianceColor")
	},
		1, // No multisampling needed for generation
		"IrradianceFBO"
	);

	BakeProgram program(irradianceShader->getID(), "Irradiance bake setup");
	program.setupCube(captureProjection, "environmentMap", IBLSlots::IRRADIANCE, mSkyboxCubemap->getTextureID());

	// Render to all six cubemap faces
	for (unsigned int i = 0; i < 6; ++i)
	{
		program.setView(captureViews[i]);
		fbo->attachExternalTexture(
			GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
			irradianceCubemapID,
			0
		);
		gl::drawCube("Irradiance bake draw");
	}

	fbo->unbind();
}

void EnvironmentMap::generatePrefilterMap(const std::shared_ptr<Shader>& prefilterShader)
{
	LOG_DEBUG(logging::gGraphicsLogger, "Generating Prefilter Map ({}x{}, {} mips)...", PREFILTER_MAP_SIZE, PREFILTER_MAP_SIZE, PREFILTER_MAX_MIP_LEVELS);

	mPrefilterCubemap = std::make_unique<Texture>(Texture::createEmptyCubemap(PREFILTER_MAP_SIZE, Texture::Format::RGB16F));
	const auto prefilterCubemapID = mPrefilterCubemap->getTextureID();
	{
		const gl::ResourceErrorScope errors;
		glad_glTextureParameteri(prefilterCubemapID, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glad_glGenerateTextureMipmap(prefilterCubemapID);
		errors.requireSuccess("Prefilter mip allocation");
	}

	// Create framebuffer for prefilter map rendering
	auto fbo = std::make_unique<FrameBuffer>(
		PREFILTER_MAP_SIZE, // Initial size, will be resized per mip
		PREFILTER_MAP_SIZE,
		std::vector<FrameBufferAttachmentSpecification>{
		FrameBufferAttachmentSpecification(FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA16F, "PrefilterColor")
	},
		1, // No multisampling
		"PrefilterFBO"
	);

	BakeProgram program(prefilterShader->getID(), "Prefilter bake setup");
	program.setupCube(captureProjection, "environmentMap", IBLSlots::PREFILTER, mSkyboxCubemap->getTextureID());

	// Process each mip level
	for (unsigned int mip = 0; mip < PREFILTER_MAX_MIP_LEVELS; ++mip)
	{
		// Resize based on mip level
		// Use std::max to prevent 0x0 dimension for the last mip level if size isn't power of 2
		unsigned int mipWidth = std::max(1u, static_cast<unsigned int>(PREFILTER_MAP_SIZE * std::pow(0.5, mip)));
		unsigned int mipHeight = std::max(1u, static_cast<unsigned int>(PREFILTER_MAP_SIZE * std::pow(0.5, mip)));
		fbo->resize(mipWidth, mipHeight); // Framebuffer handles its own resizing

		// Calculate roughness for this mip level
		float roughness = static_cast<float>(mip) / static_cast<float>(PREFILTER_MAX_MIP_LEVELS - 1);
		program.setRoughness(roughness);

		// Render to all six faces for this mip level
		for (unsigned int i = 0; i < 6; ++i)
		{
			program.setView(captureViews[i]);
			fbo->attachExternalTexture(
				GL_COLOR_ATTACHMENT0,
				GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
				prefilterCubemapID,
				mip
			);
			gl::drawCube("Prefilter bake draw");
		}

		fbo->unbind();
	}
}

void EnvironmentMap::generateBRDFLUT(const std::shared_ptr<Shader>& brdfShader)
{
	LOG_DEBUG(logging::gGraphicsLogger, "Generating BRDF LUT ({}x{})...", BRDF_LUT_SIZE, BRDF_LUT_SIZE);
	mBRDFLUT = std::make_unique<Texture>(BRDF_LUT_SIZE, BRDF_LUT_SIZE, Texture::Format::RG);
	const auto brdfLUTID = mBRDFLUT->getTextureID();
	{
		const gl::ResourceErrorScope errors;
		glad_glTextureParameteri(brdfLUTID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glad_glTextureParameteri(brdfLUTID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		errors.requireSuccess("BRDF lookup texture setup");
	}

	// Create framebuffer for BRDF LUT generation
	auto fbo = std::make_unique<FrameBuffer>(
		BRDF_LUT_SIZE,
		BRDF_LUT_SIZE,
		std::vector<FrameBufferAttachmentSpecification>{
		FrameBufferAttachmentSpecification(FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RG16F, "BRDFColor")
	},
		1, // No multisampling
		"BRDFLUT_FBO"
	);

	// Render the BRDF integration map
	fbo->attachExternalTexture(GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, brdfLUTID, 0);
	const BakeProgram program(brdfShader->getID(), "BRDF bake setup");
	gl::drawQuad("BRDF bake draw");
	fbo->unbind();
}

// Texture binding utilities
void EnvironmentMap::bindIrradiance(const int slot) const
{
	if (mIrradianceCubemap) mIrradianceCubemap->bind(slot);
	else LOG_WARN(logging::gGraphicsLogger, "Attempted to bind null Irradiance map.");
}

void EnvironmentMap::bindPrefilter(const int slot) const
{
	if (mPrefilterCubemap) mPrefilterCubemap->bind(slot);
	else LOG_WARN(logging::gGraphicsLogger, "Attempted to bind null Prefilter map.");
}

void EnvironmentMap::bindBRDFLUT(const int slot) const
{
	if (mBRDFLUT) mBRDFLUT->bind(slot);
	else LOG_WARN(logging::gGraphicsLogger, "Attempted to bind null BRDF LUT.");
}

void EnvironmentMap::unbindIrradiance(const int slot) const
{
	if (mIrradianceCubemap) mIrradianceCubemap->unbind(slot);
}

void EnvironmentMap::unbindPrefilter(const int slot) const
{
	if (mPrefilterCubemap) mPrefilterCubemap->unbind(slot);
}

void EnvironmentMap::unbindBRDFLUT(const int slot) const
{
	if (mBRDFLUT) mBRDFLUT->unbind(slot);
}

void EnvironmentMap::drawSkybox(const std::shared_ptr<Shader>& skyboxShader) const
{
	if (!skyboxShader)
	{
		LOG_ERROR(logging::gGraphicsLogger, "Attempted to draw skybox with null shader.");
		return;
	}
	if (!mSkyboxCubemap)
	{
		LOG_ERROR(logging::gGraphicsLogger, "Attempted to draw null skybox cubemap.");
		return;
	}
	GL_CHECK(glDepthFunc(GL_LEQUAL));
	skyboxShader->use();
	skyboxShader->setFloat("iblIntensity", intensity);
	skyboxShader->setInt("skybox", IBLSlots::SKYBOX); // Use defined slot
	mSkyboxCubemap->bind(IBLSlots::SKYBOX);
	gl::drawCube();
	mSkyboxCubemap->unbind(IBLSlots::SKYBOX); // Unbind after drawing
	GL_CHECK(glDepthFunc(GL_LESS));

}
