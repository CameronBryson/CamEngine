#pragma once

#include "Engine/Util/OpenGLUtil.hpp"
#include <glm/mat4x4.hpp>

// Bake inputs are required before any face can be submitted. Keep their
// checked setup separate from the per-frame uniform and sampler paths.
class BakeProgram
{
public:
	BakeProgram(GLuint program, const char* stage) : mProgram(program), mStage(stage)
	{
		const gl::ResourceErrorScope errors;
		glad_glUseProgram(program);
		errors.requireSuccess(stage);
	}

	void setupCube(const glm::mat4& projection, const char* sampler, GLuint unit, GLuint texture)
	{
		const gl::ResourceErrorScope errors;
		mView = location("view");
		glad_glUniformMatrix4fv(location("projection"), 1, GL_FALSE, &projection[0][0]);
		glad_glUniform1i(location(sampler), unit);
		glad_glBindTextureUnit(unit, texture);
		errors.requireSuccess(mStage);
	}

	void setView(const glm::mat4& view) const
	{
		const gl::ResourceErrorScope errors;
		glad_glUniformMatrix4fv(mView, 1, GL_FALSE, &view[0][0]);
		errors.requireSuccess(mStage);
	}

	void setRoughness(float roughness) const
	{
		const gl::ResourceErrorScope errors;
		glad_glUniform1f(location("roughness"), roughness);
		errors.requireSuccess(mStage);
	}

private:
	GLint location(const char* name) const
	{
		// As in Shader, optimized-out uniforms are legal. The caller checks
		// both the lookup and upload before drawing.
		return glad_glGetUniformLocation(mProgram, name);
	}

	GLuint mProgram;
	const char* mStage;
	GLint mView = -1;
};
