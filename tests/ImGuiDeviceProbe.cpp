#include "pch.hpp"
#include "ImGuiDeviceProbe.hpp"
#include "Verification.hpp"
#include "Bindings/imgui_impl_opengl3_loader.h"

namespace
{
	using startup_fixture::ImGuiDeviceFailure;
	ImGuiDeviceFailure failure;
	ImGL3WProcs original;
	int sourceCalls = 0;
	int deletedShaders = 0;
	int deletedBuffers = 0;
	int deletedTextures = 0;
	GLint linkStatus = -1;
	GLuint linkedProgram = 0;

	void APIENTRY shaderSource(GLuint shader, GLsizei count, const GLchar* const* source, const GLint* length)
	{
		++sourceCalls;
		if (failure == ImGuiDeviceFailure::Compile && sourceCalls == 1)
		{
			const GLchar* invalid = "#version 460\ninvalid_shader_fixture\n";
			return original.gl.ShaderSource(shader, 1, &invalid, nullptr);
		}
		if (failure == ImGuiDeviceFailure::Link && sourceCalls == 2)
		{
			const GLchar* mismatched = "#version 460\nuniform vec3 ProjMtx; out vec4 color;"
				"void main() { color = vec4(ProjMtx, 1.0); }";
			return original.gl.ShaderSource(shader, 1, &mismatched, nullptr);
		}
		original.gl.ShaderSource(shader, count, source, length);
	}

	void APIENTRY linkProgram(GLuint program)
	{
		linkedProgram = program;
		original.gl.LinkProgram(program);
		original.gl.GetProgramiv(program, GL_LINK_STATUS, &linkStatus);
	}

	void APIENTRY texImage2D(GLenum target, GLint level, GLint format, GLsizei width, GLsizei height,
							GLint border, GLenum channels, GLenum type, const void* pixels)
	{
		original.gl.TexImage2D(target, level, format, width, height, border, channels,
							   failure == ImGuiDeviceFailure::FontUpload ? 0 : type, pixels);
	}

	void APIENTRY deleteShader(GLuint shader)
	{
		++deletedShaders;
		original.gl.DeleteShader(shader);
	}

	void APIENTRY deleteBuffers(GLsizei count, const GLuint* buffers)
	{
		deletedBuffers += count;
		original.gl.DeleteBuffers(count, buffers);
	}

	void APIENTRY deleteTextures(GLsizei count, const GLuint* textures)
	{
		deletedTextures += count;
		original.gl.DeleteTextures(count, textures);
	}
}

void startup_fixture::installImGuiDeviceProbe(ImGuiDeviceFailure injection)
{
	failure = injection;
	original = imgl3wProcs;
	sourceCalls = deletedShaders = deletedBuffers = deletedTextures = 0;
	linkStatus = -1;
	linkedProgram = 0;
	imgl3wProcs.gl.ShaderSource = shaderSource;
	imgl3wProcs.gl.LinkProgram = linkProgram;
	imgl3wProcs.gl.TexImage2D = texImage2D;
	imgl3wProcs.gl.DeleteShader = deleteShader;
	imgl3wProcs.gl.DeleteBuffers = deleteBuffers;
	imgl3wProcs.gl.DeleteTextures = deleteTextures;
}

void startup_fixture::verifyImGuiDeviceProbe(ImGuiDeviceFailure injection)
{
	imgl3wProcs = original;
	const bool rejected = injection != ImGuiDeviceFailure::None;
	const bool compiled = injection != ImGuiDeviceFailure::Compile;
	const bool linked = compiled && injection != ImGuiDeviceFailure::Link;
	require(sourceCalls == (compiled ? 2 : 1) && sourceCalls == deletedShaders &&
			linkStatus == (compiled ? int(linked) : -1), "ImGui device probe must observe the expected compile and link results");
	if (compiled)
		require(bool(glIsProgram(linkedProgram)) != rejected, "ImGui retains only a linked, complete program");
	if (injection == ImGuiDeviceFailure::FontUpload)
		require(deletedBuffers == 2 && deletedTextures == 1, "Rejected font upload frees the candidate texture and both buffers");
}
