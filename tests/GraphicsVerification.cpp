#include "pch.hpp"
#include "Verification.hpp"

#include "Engine/Graphics/FrameBuffer.hpp"
#include "Engine/Graphics/FrameCapture.hpp"
#include "Bindings/stb_image.h"
#include "Engine/Graphics/StartupShaders.hpp"
#include "Engine/Graphics/UniformStructs.hpp"
#include "Engine/Managers/GraphicsManager.hpp"
#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <span>
#include <unordered_set>

void verifyShaderReload(const std::filesystem::path& source);
void verifyInput(GLFWwindow* window);

namespace
{
	struct HiddenContext
	{
		GLFWwindow* window = nullptr;

		~HiddenContext()
		{
			if (window)
				glfwDestroyWindow(window);
			glfwTerminate();
		}
	};

	GLuint compileStage(const std::filesystem::path& file, GLenum type)
	{
		std::ifstream input(file);
		require(input.is_open(), "Could not open " + file.string());
		const std::string source{ std::istreambuf_iterator<char>(input), {} };
		require(!source.empty(), "Empty stage " + file.string());
		const auto shader = glCreateShader(type);
		const char* code = source.c_str();
		glShaderSource(shader, 1, &code, nullptr);
		glCompileShader(shader);
		GLint ok = GL_FALSE;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if (!ok)
		{
			GLint length = 0;
			glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
			std::string info(std::max(length, 1), '\0');
			glGetShaderInfoLog(shader, length, nullptr, info.data());
			glDeleteShader(shader);
			throw std::runtime_error(file.string() + ": " + info.c_str());
		}
		return shader;
	}

	struct Program
	{
		GLuint id = glCreateProgram();

		~Program()
		{
			glDeleteProgram(id);
		}

		void attach(const std::filesystem::path& file, GLenum type) const
		{
			const auto stage = compileStage(file, type);
			glAttachShader(id, stage);
			glDeleteShader(stage);
		}

		void link(std::string_view name) const
		{
			glLinkProgram(id);
			GLint ok = GL_FALSE;
			glGetProgramiv(id, GL_LINK_STATUS, &ok);
			if (!ok)
			{
				GLint length = 0;
				glGetProgramiv(id, GL_INFO_LOG_LENGTH, &length);
				std::string info(std::max(length, 1), '\0');
				glGetProgramInfoLog(id, length, nullptr, info.data());
				throw std::runtime_error(std::string(name) + ": " + info.c_str());
			}
		}
	};

	struct BlockMember
	{
		const char* name;
		size_t offset;
		size_t matrixStride = 0;
		size_t arrayStride = 0;
	};

	constexpr BlockMember CAMERA_MEMBERS[] = {
		{ "cameraPos", offsetof(CameraData, cameraPos) },
		{ "view", offsetof(CameraData, view), sizeof(glm::vec4) },
		{ "projection", offsetof(CameraData, projection), sizeof(glm::vec4) },
		{ "viewProjection", offsetof(CameraData, viewProjection), sizeof(glm::vec4) },
		{ "inverseView", offsetof(CameraData, inverseView), sizeof(glm::vec4) },
		{ "inverseProjection", offsetof(CameraData, inverseProjection), sizeof(glm::vec4) },
		{ "inverseViewProjection", offsetof(CameraData, inverseViewProjection), sizeof(glm::vec4) },
		{ "previousView", offsetof(CameraData, previousView), sizeof(glm::vec4) },
		{ "previousProjection", offsetof(CameraData, previousProjection), sizeof(glm::vec4) },
		{ "previousViewProjection", offsetof(CameraData, previousViewProjection), sizeof(glm::vec4) },
	};

	constexpr auto POINT_OFFSET = offsetof(LightData, pointLights);
	constexpr auto SPOT_OFFSET = offsetof(LightData, spotLights);
	constexpr auto DIRECTIONAL_OFFSET = offsetof(LightData, directionalLights);
	constexpr BlockMember LIGHT_MEMBERS[] = {
		{ "counts", offsetof(LightData, counts) },
		{ "pointLights[0].position", POINT_OFFSET + offsetof(PointLightData, position) },
		{ "pointLights[0].attenuation", POINT_OFFSET + offsetof(PointLightData, attenuation) },
		{ "pointLights[0].shadowMatrices[0]", POINT_OFFSET + offsetof(PointLightData, shadowMatrices), sizeof(glm::vec4), sizeof(glm::mat4) },
		{ "spotLights[0].position", SPOT_OFFSET + offsetof(SpotLightData, position) },
		{ "spotLights[0].cutoffs", SPOT_OFFSET + offsetof(SpotLightData, cutoffs) },
		{ "spotLights[0].lightSpaceMatrix", SPOT_OFFSET + offsetof(SpotLightData, lightSpaceMatrix), sizeof(glm::vec4) },
		{ "directionalLights[0].direction", DIRECTIONAL_OFFSET + offsetof(DirectionalLightData, direction) },
		{ "directionalLights[0].lightSpaceMatrix", DIRECTIONAL_OFFSET + offsetof(DirectionalLightData, lightSpaceMatrix), sizeof(glm::vec4) },
	};

	void verifyBlock(GLuint program, const std::string& name, const char* blockName, bool expected,
					 size_t size, unsigned int binding, std::span<const BlockMember> members)
	{
		const auto block = glGetUniformBlockIndex(program, blockName);
		const auto label = name + " " + blockName;
		require((block != GL_INVALID_INDEX) == expected, label + " presence");
		if (!expected)
			return;

		GLint actualSize = 0, actualBinding = 0;
		glGetActiveUniformBlockiv(program, block, GL_UNIFORM_BLOCK_DATA_SIZE, &actualSize);
		glGetActiveUniformBlockiv(program, block, GL_UNIFORM_BLOCK_BINDING, &actualBinding);
		std::cout << label << " bytes=" << actualSize << " binding=" << actualBinding << '\n';
		require(actualSize == static_cast<GLint>(size) && actualBinding == static_cast<GLint>(binding),
				label + " size or binding mismatch");

		for (const auto& member : members)
		{
			GLuint index = GL_INVALID_INDEX;
			glGetUniformIndices(program, 1, &member.name, &index);
			const auto memberLabel = label + " " + member.name;
			require(index != GL_INVALID_INDEX, memberLabel + " missing");

			GLint offset = 0, matrixStride = 0, arrayStride = 0, rowMajor = 0, owner = -1;
			glGetActiveUniformsiv(program, 1, &index, GL_UNIFORM_OFFSET, &offset);
			glGetActiveUniformsiv(program, 1, &index, GL_UNIFORM_MATRIX_STRIDE, &matrixStride);
			glGetActiveUniformsiv(program, 1, &index, GL_UNIFORM_ARRAY_STRIDE, &arrayStride);
			glGetActiveUniformsiv(program, 1, &index, GL_UNIFORM_IS_ROW_MAJOR, &rowMajor);
			glGetActiveUniformsiv(program, 1, &index, GL_UNIFORM_BLOCK_INDEX, &owner);
			require(offset == static_cast<GLint>(member.offset) && matrixStride == static_cast<GLint>(member.matrixStride) &&
					arrayStride == static_cast<GLint>(member.arrayStride) && rowMajor == GL_FALSE &&
					owner == static_cast<GLint>(block), memberLabel + " layout mismatch");
		}
		std::cout << label << " reflected members=" << members.size() << " PASS\n";
	}

	void verifyShaders(const std::filesystem::path& source)
	{
		constexpr std::string_view cameraPrograms[] = { "GBuffer", "Deferred", "SSAO", "SSAOBlur", "SSR", "Forward" };
		std::unordered_set<std::string_view> stagePaths;
		std::unordered_set<std::string_view> names;
		for (const auto& shader : STARTUP_SHADERS)
		{
			require(names.insert(shader.name).second, "Duplicate startup shader " + std::string(shader.name));
			const Program program;
			program.attach(source / shader.vertex, GL_VERTEX_SHADER);
			program.attach(source / shader.fragment, GL_FRAGMENT_SHADER);
			stagePaths.insert(shader.vertex);
			stagePaths.insert(shader.fragment);
			if (!shader.geometry.empty())
			{
				program.attach(source / shader.geometry, GL_GEOMETRY_SHADER);
				stagePaths.insert(shader.geometry);
			}
			program.link(shader.name);
			std::cout << shader.name << " explicit compile/link PASS\n";
			const auto camera = std::ranges::find(cameraPrograms, shader.name) != std::end(cameraPrograms);
			const auto light = shader.name == "Deferred" || shader.name == "Forward";
			verifyBlock(program.id, std::string(shader.name), "CameraBlock", camera, sizeof(CameraData), CAMERA_BINDING, CAMERA_MEMBERS);
			verifyBlock(program.id, std::string(shader.name), "LightBlock", light, sizeof(LightData), LIGHT_BINDING, LIGHT_MEMBERS);
		}
		require(names.size() == 18 && stagePaths.size() == 35, "Startup shader inventory expected 18 programs and 35 unique stages");
	}

	void verifyCapture()
	{
		using Type = FrameBufferAttachmentType;
		using Format = FrameBufferTextureFormat;
		FrameBuffer target(7, 19, { { Type::Color, Format::RGBA8 }, { Type::Color, Format::RGBA16F },
									{ Type::Depth, Format::Depth32F } });
		target.bind();
		constexpr float red[] = { 1, 0, 0, 1 }, blue[] = { 0, 0, 1, 1 };
		constexpr float normal[] = { .5f, 1.f, .5f, 0.f };
		constexpr float depth = .375f;
		glClearBufferfv(GL_COLOR, 0, red);
		glClearBufferfv(GL_COLOR, 1, normal);
		glClearBufferfv(GL_DEPTH, 0, &depth);
		glEnable(GL_SCISSOR_TEST);
		glScissor(0, 0, 7, 1);
		glClearBufferfv(GL_COLOR, 0, blue);
		glClearBufferfv(GL_COLOR, 1, blue);
		const float distant = .995f;
		glClearBufferfv(GL_DEPTH, 0, &distant);
		glDisable(GL_SCISSOR_TEST);
		glPixelStorei(GL_PACK_ROW_LENGTH, 32);
		FrameCapture capture;
		capture.request();
		capture.beginFrame();
		capture.request();
		capture.geometry(target, -1.00002f);
		glClearBufferfv(GL_COLOR, 0, blue);
		capture.occlusion(target); // Uniform red channel should be omitted.
		capture.finishFrame();
		GLint read = 0, row = 0;
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
		glGetIntegerv(GL_PACK_ROW_LENGTH, &row);
		require(GLuint(read) == target.getRendererID() && row == 32, "Capture restores read and pack state");
		glPixelStorei(GL_PACK_ROW_LENGTH, 0);
		FrameBuffer::unbind();
		capture.drain();
		require(!capture.busy() && capture.status().starts_with("Saved "), capture.status());
		const auto dir = std::filesystem::u8path(capture.status().substr(6));
		require(std::filesystem::exists(dir / "final.png") && !std::filesystem::exists(dir / "ambient_occlusion.png"),
				"Keep the final image and skip uniform passes");
		int w, h, n;
		auto* pixels = stbi_load((dir / "albedo.png").string().c_str(), &w, &h, &n, 4);
		require(pixels && n == 3 && w == 7 && h == 19 && pixels[0] == 255 && pixels[18 * 7 * 4 + 2] == 255,
				"Capture preserves pre-overwrite color and top-left orientation");
		stbi_image_free(pixels);
		pixels = stbi_load((dir / "depth.png").string().c_str(), &w, &h, &n, 1);
		require(pixels && n == 1 && w == 7 && h == 19 && pixels[0] > 230 && pixels[18 * 7] < 40,
				"Near surfaces should appear bright and distant surfaces dark");
		stbi_image_free(pixels);
		pixels = stbi_load((dir / "normals.png").string().c_str(), &w, &h, &n, 4);
		require(pixels && n == 3 && pixels[1] == 255 && pixels[3] == 255, "Metallic must not become transparency");
		stbi_image_free(pixels);
	}

	void verifyFramebuffer()
	{
		const FrameBufferAttachmentSpecification color(FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA16F);
		FrameBuffer target(4, 4, { color });
		target.bind();
		require(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "4x4 RGBA16F framebuffer incomplete");
		constexpr float expected[] = { 0.25f, 1.25f, 4.0f, -0.125f };
		float actual[4]{};
		glClearBufferfv(GL_COLOR, 0, expected);
		glReadPixels(1, 1, 1, 1, GL_RGBA, GL_FLOAT, actual);
		for (size_t channel = 0; channel < std::size(expected); ++channel)
			require(nearlyEqual(actual[channel], expected[channel]), "RGBA16F clear/readback channel " + std::to_string(channel));
		std::cout << "4x4 RGBA16F framebuffer and signed HDR readback PASS\n";

		target.resize(2, 2);
		target.bind();
		GLint viewport[4]{}, width = 0, height = 0;
		glGetIntegerv(GL_VIEWPORT, viewport);
		const auto texture = target.getColorAttachment().getTextureID();
		glGetTextureLevelParameteriv(texture, 0, GL_TEXTURE_WIDTH, &width);
		glGetTextureLevelParameteriv(texture, 0, GL_TEXTURE_HEIGHT, &height);
		require(target.getWidth() == 2 && target.getHeight() == 2, "Logical framebuffer resize to 2x2");
		expectBaselineFailure("CE-RES-008", viewport[2] == 4 && viewport[3] == 4 && width == 4 && height == 4,
							  "logical 2x2 resize leaves viewport and storage 4x4");
		FrameBuffer::unbind();
	}

	void verifyModel(const std::filesystem::path& modelFile)
	{
		// Isolate node conversion from the separate VAO-zero issue (CE-RES-013).
		GLuint uploadVao = 0;
		glCreateVertexArrays(1, &uploadVao);
		glBindVertexArray(uploadVao);
		GraphicsManager graphics;
		const auto model = graphics.loadModel(modelFile.string(), "Verification triangle");
		glBindVertexArray(0);
		glDeleteVertexArrays(1, &uploadVao);

		require(model && model->getMeshes().size() == 1 && model->getMeshes().front().mesh->getVertices().size() == 3,
				"Engine imports the Assimp triangle through its mesh upload path");
		const auto& transform = model->getMeshes().front().localTransform;
		require(nearlyEqual(transform[3].x, 3.0f) && nearlyEqual(transform[3].y, 2.0f) && nearlyEqual(transform[3].z, 0.0f) &&
					nearlyEqual(transform[3].w, 1.0f) && nearlyEqual(transform[0].w, 0.0f) && nearlyEqual(transform[1].w, 0.0f),
				"CE-RES-001: nested imported translations compose into the matrix translation column");
	}
}

void verifyGraphics(const std::filesystem::path& source, const std::filesystem::path& model)
{
	HiddenContext context;
	glfwSetErrorCallback([](int code, const char* message) { std::cerr << "GLFW " << code << ": " << message << '\n'; });
	require(glfwInit() == GLFW_TRUE, "Graphics runner could not initialize GLFW");
	glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
	context.window = glfwCreateWindow(16, 16, "CamEngine verification", nullptr, nullptr);
	require(context.window != nullptr, "Graphics runner requires an OpenGL 4.6 core context");
	glfwMakeContextCurrent(context.window);
	require(gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)) && GLAD_GL_VERSION_4_6,
			"Graphics runner could not load OpenGL 4.6");
	for (const auto property : { GL_VENDOR, GL_RENDERER, GL_VERSION, GL_SHADING_LANGUAGE_VERSION })
		std::cout << glGetString(property) << '\n';
	GLint profile = 0, flags = 0;
	glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
	glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
	require((profile & GL_CONTEXT_CORE_PROFILE_BIT) && (flags & GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT),
			"Expected a forward-compatible core context");

	verifyCapture();
	verifyShaders(source);
	verifyShaderReload(source);
	verifyFramebuffer();
	verifyModel(model);
	verifyInput(context.window);
	require(glGetError() == GL_NO_ERROR, "Unexpected GL error after graphics fixtures");
	std::cout << "Graphics fixtures PASS\n";
}
