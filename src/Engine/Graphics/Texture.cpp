#include "pch.hpp"
#include "Texture.hpp"
#include "ImageInput.hpp"
#include "BakeProgram.hpp"

#include <array>
#include <stdexcept>
#include <limits>
#include <memory>
#include "Engine/Util/EngineUtil.hpp"
#include "Bindings/stb_image.h"
#include <glad/glad.h>
#include "OpenGLUtil.hpp"
#include "Shader.hpp"
#include "FrameBuffer.hpp"
#include "Engine/Util/Logging.hpp"
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>

// Constants for cubemap generation
static constexpr unsigned int ENV_MAP_SIZE = 512;

// Projection matrix for 90° FOV (for cubemap generation)
static glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);

// View matrices for each cubemap face
static glm::mat4 captureViews[] =
{
	// +X face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
	// -X face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(-1.0f, 0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
	// +Y face (Top)
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)),
	// -Y face (Bottom)
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)),
	// +Z face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
	// -Z face
	glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))
};

namespace
{
	template <typename Pixel>
	using DecodedImage = std::unique_ptr<Pixel, decltype(&stbi_image_free)>;

	std::string imagePath(std::string_view path)
	{
		if (path.empty() || path.find('\0') != std::string_view::npos)
			throw std::runtime_error("Image path is empty or contains an embedded NUL");
		return std::string(path);
	}

	void validateImageSize(unsigned int width, unsigned int height, GLenum limit = GL_MAX_TEXTURE_SIZE)
	{
		GLint maxSize = 0;
		glGetIntegerv(limit, &maxSize);
		if (maxSize <= 0 || width == 0 || height == 0 ||
			width > static_cast<unsigned int>(maxSize) || height > static_cast<unsigned int>(maxSize))
			throw std::runtime_error("Image dimensions are outside the supported texture size");
	}

	Texture allocateTexture(int width, int height, Texture::Type type)
	{
		const gl::ResourceErrorScope errors;
		GLuint id = 0;
		glad_glGenTextures(1, &id);
		Texture candidate(id, width, height, type);
		errors.requireSuccess("OpenGL texture name allocation");
		if (id == 0)
			throw std::runtime_error("Could not allocate a texture name");
		return candidate;
	}

	class TightPixelUnpack
	{
	public:
		TightPixelUnpack()
		{
			glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &mBuffer);
			if (mBuffer)
				glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
			for (size_t i = 0; i < settings.size(); ++i)
			{
				glGetIntegerv(settings[i].first, &mPrevious[i]);
				if (mPrevious[i] != settings[i].second)
					glPixelStorei(settings[i].first, settings[i].second);
			}
		}

		~TightPixelUnpack()
		{
			for (size_t i = 0; i < settings.size(); ++i)
				if (mPrevious[i] != settings[i].second)
					glPixelStorei(settings[i].first, mPrevious[i]);
			if (mBuffer)
				glBindBuffer(GL_PIXEL_UNPACK_BUFFER, mBuffer);
		}

	private:
		static constexpr std::array<std::pair<GLenum, GLint>, 5> settings = {{
			{ GL_UNPACK_ALIGNMENT, 1 }, { GL_UNPACK_ROW_LENGTH, 0 }, { GL_UNPACK_SKIP_PIXELS, 0 },
			{ GL_UNPACK_SKIP_ROWS, 0 }, { GL_UNPACK_SWAP_BYTES, GL_FALSE }
		}};
		std::array<GLint, settings.size()> mPrevious{};
		GLint mBuffer = 0;
	};

}

// OpenGL Wrapper Methods Implementation
void Texture::genTextures(const unsigned int count, unsigned int* textureIDs)
{
	GL_CHECK(glGenTextures(count, textureIDs));
}

void Texture::deleteTextures(const unsigned int count, const unsigned int* textureIDs)
{
	GL_CHECK(glDeleteTextures(count, textureIDs));
}

void Texture::bindTexture(const unsigned int target, const unsigned int textureID)
{
	GL_CHECK(glBindTexture(target, textureID));
}

void Texture::activeTexture(const unsigned int textureUnit)
{
	GL_CHECK(glActiveTexture(textureUnit));
}

void Texture::texImage2D(const unsigned int target, const int level, const int internalFormat,
						 const int width, const int height, const int border, const unsigned int format,
						 const unsigned int type, const void* data)
{
	GL_CHECK(glTexImage2D(target, level, internalFormat, width, height, border, format, type, data));
}

void Texture::texImage2DMultisample(const unsigned int target, const int samples, const int internalFormat,
									const int width, const int height, const bool fixedSampleLocations)
{
	GL_CHECK(glTexImage2DMultisample(target, samples, internalFormat, width, height, fixedSampleLocations));
}

void Texture::genMipmap(const unsigned int target)
{
	GL_CHECK(glGenerateMipmap(target));
}

void Texture::texParameteri(const unsigned int target, const unsigned int pname, const int param)
{
	GL_CHECK(glTexParameteri(target, pname, param));
}

void Texture::texParameterfv(const unsigned int target, const unsigned int pname, const float* params)
{
	GL_CHECK(glTexParameterfv(target, pname, params));
}

void Texture::framebufferTexture(unsigned int target, unsigned int attachment,
								 unsigned int texture, int level)
{
	GL_CHECK(glFramebufferTexture(target, attachment, texture, level));
}

void Texture::framebufferTexture2D(const unsigned int target, const unsigned int attachment,
								   const unsigned int textarget, const unsigned int texture, const int level)
{
	GL_CHECK(glFramebufferTexture2D(target, attachment, textarget, texture, level));
}

Texture::Texture(int width, int height, Format format)
{
	validateImageSize(width, height);
	auto candidate = allocateTexture(width, height, Type::TEXTURE_2D);
	const gl::ResourceErrorScope errors;
	glad_glBindTexture(GL_TEXTURE_2D, candidate.mTextureID);
	errors.requireSuccess("OpenGL texture binding");
	glad_glTexImage2D(GL_TEXTURE_2D, 0, toGLInternalFormat(format), width, height, 0,
				 toGLFormat(format), toGLType(format), nullptr);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glad_glBindTexture(GL_TEXTURE_2D, 0);
	errors.requireSuccess("OpenGL texture upload");
	candidate.mFormat = format;
	*this = std::move(candidate);
}

Texture::Texture(std::string_view filePath, bool srgb)
{
	const auto path = imagePath(filePath);
	const auto bytes = image_input::readFile(path);
	stbi_set_flip_vertically_on_load_thread(false);
	int width = 0, height = 0, channels = 0;
	DecodedImage<stbi_uc> data(stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()),
													  &width, &height, &channels, 0), stbi_image_free);
	if (!data)
		throw std::runtime_error(fmt::format("Could not decode image: {}", stbi_failure_reason()));

	*this = uploadImage(width, height, channels, data.get(), srgb);
}

Texture::Texture(const aiTexture* image)
{
	if (!image || !image->pcData || image->mWidth == 0)
		throw std::runtime_error("Embedded texture has no image data");

	if (image->mHeight == 0)
	{
		if (image->mWidth > static_cast<unsigned int>(std::numeric_limits<int>::max()))
			throw std::runtime_error("Embedded texture byte length exceeds stb's input range");

		image_input::validateHdr({ reinterpret_cast<const char*>(image->pcData), image->mWidth });
		stbi_set_flip_vertically_on_load_thread(false);
		int width = 0, height = 0, channels = 0;
		DecodedImage<stbi_uc> data(
			stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(image->pcData),
								 static_cast<int>(image->mWidth), &width, &height, &channels, 0),
			stbi_image_free);
		if (!data)
			throw std::runtime_error(fmt::format("Could not decode embedded image: {}", stbi_failure_reason()));

		// Preserve the existing embedded-image format policy.
		*this = uploadImage(width, height, channels, data.get(), channels == 4);
		return;
	}

	validateImageSize(image->mWidth, image->mHeight);
	static_assert(sizeof(aiTexel) == 4);
	*this = uploadImage(static_cast<int>(image->mWidth), static_cast<int>(image->mHeight),
						4, image->pcData, true, GL_BGRA);
}

Texture Texture::uploadImage(int width, int height, int channels, const void* data, bool srgb, GLenum sourceFormat)
{
	validateImageSize(width, height);
	if (channels < 1 || channels > 4)
		throw std::runtime_error("Decoded image must contain one to four channels");

	constexpr Format formats[] = { Format::R, Format::RG, Format::RGB, Format::RGBA };
	const Format format = formats[channels - 1];
	GLenum internalFormat = toGLInternalFormat(format);
	if (srgb && format == Format::RGB)
		internalFormat = GL_SRGB;
	if (srgb && format == Format::RGBA)
		internalFormat = GL_SRGB_ALPHA;

	auto candidate = allocateTexture(width, height, Type::TEXTURE_2D);
	const TightPixelUnpack unpack;
	const gl::ResourceErrorScope errors;
	const GLint wrap = format == Format::RGBA ? GL_CLAMP_TO_EDGE : GL_REPEAT;
	glad_glBindTexture(GL_TEXTURE_2D, candidate.mTextureID);
	errors.requireSuccess("OpenGL texture binding");
	glad_glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0,
				 sourceFormat ? sourceFormat : toGLFormat(format), GL_UNSIGNED_BYTE, data);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glad_glGenerateMipmap(GL_TEXTURE_2D);
	glad_glBindTexture(GL_TEXTURE_2D, 0);
	errors.requireSuccess("OpenGL texture upload");
	candidate.mFormat = format;
	return candidate;
}

Texture::Texture(std::string_view equirectangularMapPath, const std::shared_ptr<Shader>& equirectShader)
{
	if (!equirectShader || !equirectShader->getID())
		throw std::runtime_error("Panorama conversion requires a linked shader");

	const auto path = imagePath(equirectangularMapPath);
	int width = 0, height = 0;
	auto data = [&] {
		const auto bytes = image_input::readFile(path);
		stbi_set_flip_vertically_on_load_thread(true);
		return DecodedImage<float>(stbi_loadf_from_memory(bytes.data(), static_cast<int>(bytes.size()),
																 &width, &height, nullptr, STBI_rgb), stbi_image_free);
	}();
	if (!data)
		throw std::runtime_error(fmt::format("Could not decode panorama: {}", stbi_failure_reason()));
	validateImageSize(width, height);

	// Solar highlights can overflow RGB16F and spread infinities through the IBL bake.
	constexpr float maxHalf = 65504.0f;
	const size_t channels = static_cast<size_t>(width) * height * STBI_rgb;
	float* pixels = data.get();
	for (size_t i = 0; i < channels; ++i)
	{
		if (pixels[i] > maxHalf)
			pixels[i] = maxHalf;
	}

	const auto panorama = allocateTexture(width, height, Type::TEXTURE_2D);
	{
		const TightPixelUnpack unpack;
		const gl::ResourceErrorScope errors;
		glad_glBindTexture(GL_TEXTURE_2D, panorama.mTextureID);
		errors.requireSuccess("Panorama texture binding");
		glad_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, data.get());
		glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		errors.requireSuccess("Panorama texture upload");
	}
	data.reset();

	auto cubemap = createEmptyCubemap(ENV_MAP_SIZE, Format::RGB16F);
	FrameBuffer fbo(ENV_MAP_SIZE, ENV_MAP_SIZE,
		{ { FrameBufferAttachmentType::Depth, FrameBufferTextureFormat::Depth24 } }, 1, "Panorama conversion");

	BakeProgram program(equirectShader->getID(), "Panorama conversion setup");
	program.setupCube(captureProjection, "equirectangularMap", 0, panorama.mTextureID);
	for (unsigned int face = 0; face < 6; ++face)
	{
		program.setView(captureViews[face]);
		fbo.attachExternalTexture(GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
								  cubemap.mTextureID, 0);
		gl::drawCube("Panorama conversion draw");
	}
	fbo.unbind();
	*this = std::move(cubemap);
}

// Create a texture from an existing OpenGL texture ID
Texture::Texture(const GLuint textureID, const int width, const int height, const Type type)
	: mTextureID(textureID), mWidth(width), mHeight(height), mType(type)
{
}

// Destructor - clean up GL resources
Texture::~Texture()
{
	if (mTextureID != 0)
	{
		deleteTextures(1, &mTextureID);
		mTextureID = 0;
	}
}

// Move constructor
Texture::Texture(Texture&& other) noexcept
	: mTextureID(other.mTextureID)
	, mWidth(other.mWidth)
	, mHeight(other.mHeight)
	, mType(other.mType)
	, mFormat(other.mFormat)
{
	// Null out the other texture ID to prevent double deletion
	other.mTextureID = 0;
}

// Move assignment operator
Texture& Texture::operator=(Texture&& other) noexcept
{
	if (this != &other)
	{
		// Clean up existing resources
		if (mTextureID != 0)
		{
			deleteTextures(1, &mTextureID);
		}

		// Move resources from other
		mTextureID = other.mTextureID;
		mWidth = other.mWidth;
		mHeight = other.mHeight;
		mType = other.mType;
		mFormat = other.mFormat;

		// Null out the other texture ID
		other.mTextureID = 0;
	}
	return *this;
}

// Bind the texture to a specified texture slot
void Texture::bind(unsigned int slot) const
{
	if (slot >= 32) // OpenGL guarantees at least 32 texture units
	{
		LOG_WARN(logging::gGraphicsLogger, "Texture slot {} is out of range (0-31).", slot);
		return;
	}

	// First unbind anything in this slot
	unbind(slot);

	// Then bind our texture to the appropriate target
	activeTexture(GL_TEXTURE0 + slot);
	GLenum target = toGLTextureTarget(mType);
	bindTexture(target, mTextureID);
}

// Unbind any texture from a specified texture slot
void Texture::unbind(unsigned int slot)
{
	if (slot >= 32) // OpenGL guarantees at least 32 texture units
	{
		LOG_WARN(logging::gGraphicsLogger, "Texture slot {} is out of range (0-31).", slot);
		return;
	}

	activeTexture(GL_TEXTURE0 + slot);
	bindTexture(GL_TEXTURE_2D, 0);
	bindTexture(GL_TEXTURE_CUBE_MAP, 0);
}

bool Texture::hasAlpha() const
{
	// Check if the format contains an alpha channel
	switch (mFormat)
	{
	case Format::RGBA:
	case Format::RGBA16F:
		return true;

		// Special case for sRGB formats that might be set during loading
		// Check the texture format at the OpenGL level
	case Format::RGB:
	case Format::RGB16F:
	{
		// For textures loaded from files, we might have an sRGB format with alpha
		// Bind the texture to check its actual format
		if (mTextureID != 0)
		{
			// Use a temporary binding to query the format
			GLenum target = toGLTextureTarget(mType);
			GL_CHECK(glActiveTexture(GL_TEXTURE31)); // Use a consistent slot for querying
			GL_CHECK(glBindTexture(target, mTextureID));

			// Query the internal format
			GLint internalFormat;
			GL_CHECK(glGetTexLevelParameteriv(target, 0, GL_TEXTURE_INTERNAL_FORMAT, &internalFormat));

			// Unbind
			GL_CHECK(glBindTexture(target, 0));

			// Check if the actual format has alpha
			return (internalFormat == GL_RGBA8 ||
					internalFormat == GL_RGBA16F ||
					internalFormat == GL_SRGB_ALPHA ||
					internalFormat == GL_SRGB8_ALPHA8);
		}
		return false;
	}

	// Other formats that don't have alpha
	case Format::R:
	case Format::RG:
	case Format::R32F:
	case Format::Depth:
	case Format::DepthStencil:
	default:
		return false;
	}
}


// Configure texture as a shadow sampler
void Texture::setShadowSamplerParameters()
{
	const gl::ResourceErrorScope errors;
	const bool cube = mType == Type::CUBEMAP;
	const GLint wrap = cube ? GL_CLAMP_TO_EDGE : GL_CLAMP_TO_BORDER;
	glad_glTextureParameteri(mTextureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glad_glTextureParameteri(mTextureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glad_glTextureParameteri(mTextureID, GL_TEXTURE_WRAP_S, wrap);
	glad_glTextureParameteri(mTextureID, GL_TEXTURE_WRAP_T, wrap);
	glad_glTextureParameteri(mTextureID, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
	glad_glTextureParameteri(mTextureID, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
	if (cube)
		glad_glTextureParameteri(mTextureID, GL_TEXTURE_WRAP_R, wrap);
	else
	{
		const float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
		glad_glTextureParameterfv(mTextureID, GL_TEXTURE_BORDER_COLOR, borderColor);
	}
	errors.requireSuccess("Shadow texture sampling");
}

// Configure texture as a normal map
void Texture::setNormalSamplerParameters()
{
	bind(31); // Use a consistent slot for configuration

	if (mType == Type::TEXTURE_2D)
	{
		// Disable depth comparison mode
		texParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
		texParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		texParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		texParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		texParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	}
	else if (mType == Type::CUBEMAP)
	{
		// For cubemaps, we still set them as a type of shadow sampler
		texParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
		texParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
		texParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		texParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}

	unbind(31);
}

// Set texture filtering modes
void Texture::setFilterMode(const FilterMode minFilter, const FilterMode magFilter)
{
	bind(31); // Use a consistent slot for configuration

	GLenum target = toGLTextureTarget(mType);
	texParameteri(target, GL_TEXTURE_MIN_FILTER, toGLFilterMode(minFilter));
	texParameteri(target, GL_TEXTURE_MAG_FILTER, toGLFilterMode(magFilter));

	unbind(31);
}

// Set texture wrapping modes
void Texture::setWrapMode(const WrapMode wrapS, const WrapMode wrapT, const WrapMode wrapR)
{
	bind(31); // Use a consistent slot for configuration

	GLenum target = toGLTextureTarget(mType);
	texParameteri(target, GL_TEXTURE_WRAP_S, toGLWrapMode(wrapS));
	texParameteri(target, GL_TEXTURE_WRAP_T, toGLWrapMode(wrapT));

	if (mType == Type::CUBEMAP)
	{
		texParameteri(target, GL_TEXTURE_WRAP_R, toGLWrapMode(wrapR));
	}

	unbind(31);
}

// Set compare mode for shadow sampling
void Texture::setCompareMode(const CompareMode mode, const CompareFunc func)
{
	bind(31); // Use a consistent slot for configuration

	GLenum target = toGLTextureTarget(mType);

	if (mode == CompareMode::CompareRefToTexture)
	{
		texParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
		texParameteri(target, GL_TEXTURE_COMPARE_FUNC, toGLCompareFunc(func));
	}
	else
	{
		texParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_NONE);
	}

	unbind(31);
}

// Set border color for WrapMode::ClampToBorder
void Texture::setBorderColor(const glm::vec4& color)
{
	bind(31); // Use a consistent slot for configuration

	GLenum target = toGLTextureTarget(mType);
	float borderColor[] = { color.r, color.g, color.b, color.a };
	texParameterfv(target, GL_TEXTURE_BORDER_COLOR, borderColor);

	unbind(31);
}

// Generate mipmaps for the texture
void Texture::generateMipmaps()
{
	bind(31); // Use a consistent slot for configuration

	GLenum target = toGLTextureTarget(mType);
	genMipmap(target);

	unbind(31);
}

// Static helper methods

Texture Texture::createEmptyCubemap(int size, Format format)
{
	validateImageSize(size, size, GL_MAX_CUBE_MAP_TEXTURE_SIZE);
	auto candidate = allocateTexture(size, size, Type::CUBEMAP);
	const gl::ResourceErrorScope errors;
	glad_glBindTexture(GL_TEXTURE_CUBE_MAP, candidate.mTextureID);
	errors.requireSuccess("OpenGL cubemap binding");

	for (unsigned int face = 0; face < 6; ++face)
	{
		glad_glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, toGLInternalFormat(format),
					 size, size, 0, toGLFormat(format), toGLType(format), nullptr);
	}
	glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	glad_glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
	errors.requireSuccess("OpenGL cubemap upload");
	candidate.mFormat = format;
	return candidate;
}

// Convert enum values to OpenGL constants
GLenum Texture::toGLInternalFormat(const Format format)
{
	switch (format)
	{
	case Format::R:          return GL_R8;
	case Format::RG:         return GL_RG8;
	case Format::RGB:        return GL_RGB8;
	case Format::RGBA:       return GL_RGBA8;
	case Format::RGB16F:     return GL_RGB16F;
	case Format::RGBA16F:    return GL_RGBA16F;
	case Format::R32F:       return GL_R32F;
	case Format::Depth:      return GL_DEPTH_COMPONENT24;
	case Format::DepthStencil: return GL_DEPTH24_STENCIL8;
	default:                 return GL_RGBA8;
	}
}

GLenum Texture::toGLFormat(const Format format)
{
	switch (format)
	{
	case Format::R:          return GL_RED;
	case Format::RG:         return GL_RG;
	case Format::RGB:        return GL_RGB;
	case Format::RGBA:       return GL_RGBA;
	case Format::RGB16F:     return GL_RGB;
	case Format::RGBA16F:    return GL_RGBA;
	case Format::R32F:       return GL_RED;
	case Format::Depth:      return GL_DEPTH_COMPONENT;
	case Format::DepthStencil: return GL_DEPTH_STENCIL;
	default:                 return GL_RGBA;
	}
}

GLenum Texture::toGLType(const Format format)
{
	switch (format)
	{
	case Format::R:          return GL_UNSIGNED_BYTE;
	case Format::RG:         return GL_UNSIGNED_BYTE;
	case Format::RGB:        return GL_UNSIGNED_BYTE;
	case Format::RGBA:       return GL_UNSIGNED_BYTE;
	case Format::RGB16F:     return GL_FLOAT;
	case Format::RGBA16F:    return GL_FLOAT;
	case Format::R32F:       return GL_FLOAT;
	case Format::Depth:      return GL_FLOAT;
	case Format::DepthStencil: return GL_UNSIGNED_INT_24_8;
	default:                 return GL_UNSIGNED_BYTE;
	}
}

GLenum Texture::toGLFilterMode(const FilterMode mode)
{
	switch (mode)
	{
	case FilterMode::Nearest:             return GL_NEAREST;
	case FilterMode::Linear:              return GL_LINEAR;
	case FilterMode::NearestMipmapNearest: return GL_NEAREST_MIPMAP_NEAREST;
	case FilterMode::LinearMipmapNearest: return GL_LINEAR_MIPMAP_NEAREST;
	case FilterMode::NearestMipmapLinear: return GL_NEAREST_MIPMAP_LINEAR;
	case FilterMode::LinearMipmapLinear:  return GL_LINEAR_MIPMAP_LINEAR;
	default:                             return GL_LINEAR;
	}
}

GLenum Texture::toGLWrapMode(const WrapMode mode)
{
	switch (mode)
	{
	case WrapMode::Repeat:         return GL_REPEAT;
	case WrapMode::MirroredRepeat: return GL_MIRRORED_REPEAT;
	case WrapMode::ClampToEdge:    return GL_CLAMP_TO_EDGE;
	case WrapMode::ClampToBorder:  return GL_CLAMP_TO_BORDER;
	default:                      return GL_REPEAT;
	}
}

GLenum Texture::toGLCompareFunc(const CompareFunc func)
{
	switch (func)
	{
	case CompareFunc::LessEqual:     return GL_LEQUAL;
	case CompareFunc::GreaterEqual:  return GL_GEQUAL;
	case CompareFunc::Less:          return GL_LESS;
	case CompareFunc::Greater:       return GL_GREATER;
	case CompareFunc::Equal:         return GL_EQUAL;
	case CompareFunc::NotEqual:      return GL_NOTEQUAL;
	case CompareFunc::Always:        return GL_ALWAYS;
	case CompareFunc::Never:         return GL_NEVER;
	default:                        return GL_LEQUAL;
	}
}

GLenum Texture::toGLTextureTarget(const Type type)
{
	switch (type)
	{
	case Type::TEXTURE_2D:      return GL_TEXTURE_2D;
	case Type::CUBEMAP: return GL_TEXTURE_CUBE_MAP;
	default:                  return GL_TEXTURE_2D;
	}
}
