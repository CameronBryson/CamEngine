#include "pch.hpp"
#include "Verification.hpp"

#include "Engine/Graphics/FrameBuffer.hpp"
#include "Engine/Graphics/StartupShaders.hpp"
#include "Engine/Managers/GraphicsManager.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <initializer_list>
#include <glad/glad.h>

namespace
{
	namespace fs = std::filesystem;
	using ProgramIds = std::array<GLuint, std::size(STARTUP_SHADERS)>;
	using Color = std::array<float, 4>;

	constexpr std::string_view TRIANGLE_VERTEX = R"(#version 460 core
layout(location = 0) out vec3 stageColor;
void main()
{
	const vec2 positions[3] = vec2[3](vec2(-1, -1), vec2(3, -1), vec2(-1, 3));
	gl_Position = vec4(positions[gl_VertexID], 0, 1);
	stageColor = vec3(0.25, 0.5, 0.75);
}
)";

	constexpr std::string_view COLOR_FRAGMENT = R"(#version 460 core
layout(location = 0) in vec3 stageColor;
layout(location = 0) out vec4 pixel;
void main() { pixel = vec4(stageColor, 1); }
)";

	constexpr std::string_view EDITED_FRAGMENT = R"(#version 460 core
layout(location = 0) in vec3 stageColor;
layout(location = 0) out vec4 pixel;
void main() { pixel = vec4(stageColor.bgr, 1); }
)";

	void writeStage(const fs::path& path, std::string_view source)
	{
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		output.exceptions(std::ios::failbit | std::ios::badbit);
		output << source;
		output.close();
	}

	void writeGeometry(const fs::path& path, std::string_view colorType, std::string_view color)
	{
		writeStage(path, fmt::format(R"(#version 460 core
layout(triangles) in;
layout(triangle_strip, max_vertices = 3) out;
layout(location = 0) out {} stageColor;
void main()
{{
	for (int i = 0; i < 3; ++i)
	{{
		gl_Position = gl_in[i].gl_Position;
		stageColor = {};
		EmitVertex();
	}}
	EndPrimitive();
}}
)", colorType, color));
	}

	ProgramIds readPrograms(GraphicsManager& graphics)
	{
		ProgramIds ids{};
		for (size_t i = 0; i < ids.size(); ++i)
		{
			const std::string name(STARTUP_SHADERS[i].name);
			const auto program = graphics.getShader(name);
			require(program && program->isCompiled(), name + " must be published");
			ids[i] = program->getID();
			GLint linked = GL_FALSE, attached = -1;
			glGetProgramiv(ids[i], GL_LINK_STATUS, &linked);
			glGetProgramiv(ids[i], GL_ATTACHED_SHADERS, &attached);
			require(linked == GL_TRUE && attached == 0, name + " must link and release intermediate stages");
		}
		return ids;
	}

	void expectReload(const ProgramIds& before, const ProgramIds& after,
					  std::initializer_list<std::string_view> retained = {})
	{
		constexpr std::string_view bakePrograms[] = { "equirectangularToCubemap", "irradiance", "prefilter", "brdf" };
		for (size_t i = 0; i < before.size(); ++i)
		{
			const auto name = STARTUP_SHADERS[i].name;
			const bool bake = std::ranges::find(bakePrograms, name) != std::end(bakePrograms);
			const bool failed = std::ranges::find(retained, name) != retained.end();
			require((before[i] == after[i]) == (bake || failed), "Unexpected shader publication for " + std::string(name));
		}
	}

	void expectPixel(GraphicsManager& graphics, const std::string& name, const Color& expected)
	{
		GLuint vao = 0;
		glCreateVertexArrays(1, &vao);
		glBindVertexArray(vao);
		const FrameBufferAttachmentSpecification color(FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA16F);
		FrameBuffer target(4, 4, { color });
		target.bind();
		constexpr Color clear{};
		glClearBufferfv(GL_COLOR, 0, clear.data());
		graphics.getShader(name)->use();
		glDrawArrays(GL_TRIANGLES, 0, 3);
		Color actual{};
		glReadPixels(1, 1, 1, 1, GL_RGBA, GL_FLOAT, actual.data());
		glUseProgram(0);
		FrameBuffer::unbind();
		glBindVertexArray(0);
		glDeleteVertexArrays(1, &vao);
		for (size_t channel = 0; channel < expected.size(); ++channel)
			require(nearlyEqual(expected[channel], actual[channel]), name + " reload pixel channel " + std::to_string(channel));
	}
}

void verifyShaderReload(const std::filesystem::path& source)
{
	const auto directory = fs::current_path() / "r04-shaders";
	fs::copy(source, directory, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
	GraphicsManager graphics;
	require(graphics.loadStartupShaders(directory), "All production startup programs must load");
	const auto startup = readPrograms(graphics);
	const auto oldForward = graphics.getShader("Forward")->getID();

	for (const auto* stage : { "skybox.vert", "pointshadow.vert" })
		writeStage(directory / stage, TRIANGLE_VERTEX);
	for (const auto* stage : { "skybox.frag", "pointshadow.frag" })
		writeStage(directory / stage, COLOR_FRAGMENT);
	writeGeometry(directory / "pointshadow.geom", "vec3", "vec3(0.5, 0.25, 0.75)");
	require(fs::remove(directory / "brdf.frag"), "Remove bake-only source after startup");

	graphics.reloadShaders(directory);
	const auto baseline = readPrograms(graphics);
	expectReload(startup, baseline);
	// Forward is replaced last, so no later candidate can reuse its retired ID.
	require(glIsProgram(oldForward) == GL_FALSE, "Reload must release the displaced program");
	constexpr Color skyboxColor{ 0.25f, 0.5f, 0.75f, 1.0f };
	constexpr Color geometryColor{ 0.5f, 0.25f, 0.75f, 1.0f };
	expectPixel(graphics, "Skybox", skyboxColor);
	expectPixel(graphics, "PointShadowMap", geometryColor);

	writeStage(directory / "skybox.frag", "#version 460 core\n#error R04 syntax control\n");
	writeGeometry(directory / "pointshadow.geom", "vec4", "vec4(0.25, 0.5, 0.75, 1)");
	require(fs::remove(directory / "hdr.frag"), "Remove active fragment source");
	writeStage(directory / "fxaa.frag", "");
	graphics.reloadShaders(directory);
	const auto retained = readPrograms(graphics);
	expectReload(baseline, retained, { "Skybox", "PointShadowMap", "HDR", "FXAA" });
	expectPixel(graphics, "Skybox", skyboxColor);
	expectPixel(graphics, "PointShadowMap", geometryColor);

	fs::copy_file(source / "hdr.frag", directory / "hdr.frag");
	fs::copy_file(source / "fxaa.frag", directory / "fxaa.frag", fs::copy_options::overwrite_existing);
	writeStage(directory / "skybox.frag", EDITED_FRAGMENT);
	writeGeometry(directory / "pointshadow.geom", "vec3", "vec3(0.75, 0.5, 0.25)");
	graphics.reloadShaders(directory);
	expectReload(retained, readPrograms(graphics));
	expectPixel(graphics, "Skybox", { 0.75f, 0.5f, 0.25f, 1.0f });
	expectPixel(graphics, "PointShadowMap", { 0.75f, 0.5f, 0.25f, 1.0f });
	std::cout << "R04 startup inventory, reload publication, retained programs and fragment/geometry pixels PASS\n";
}
