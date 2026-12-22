#include "pch.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <limits>
#include <utility>
#include "Engine/Util/OpenGLUtil.hpp"
#include "glm/mat3x3.hpp"
#include "glm/mat4x4.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include <glad/glad.h>
#include "Engine/Util/Logging.hpp"

namespace
{
	template <typename... Args>
	void reportBuildFailure(fmt::format_string<Args...> format, Args&&... args)
	{
		const auto message = fmt::format(format, std::forward<Args>(args)...);
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_ERROR
		if (const auto& logger = logging::gGraphicsLogger; logger && logger->should_log(spdlog::level::err))
		{
			LOG_ERROR(logger, "{}", message);
			return;
		}
#endif
		std::fprintf(stderr, "CamEngine: %s\n", message.c_str());
	}

	template <typename GetStatus, typename GetLog>
	std::string getInfoLog(GLuint id, GetStatus getStatus, GetLog getLog)
	{
		GLint length = 0;
		GL_CHECK(getStatus(id, GL_INFO_LOG_LENGTH, &length));
		std::string log(std::max(1, length), '\0');
		GLsizei written = 0;
		GL_CHECK(getLog(id, static_cast<GLsizei>(log.size()), &written, log.data()));
		log.resize(written);
		return log;
	}

	struct ShaderStage
	{
		const std::filesystem::path& path;
		GLenum type;
		const char* name;
		GLuint id = 0;

		~ShaderStage()
		{
			if (id)
				GL_CHECK(glDeleteShader(id));
		}

		bool compile()
		{
			std::ifstream file(path, std::ios::binary | std::ios::ate);
			if (!file)
			{
				reportBuildFailure("Could not open {} shader '{}'", name, path.string());
				return false;
			}

			const auto size = file.tellg();
			if (size <= 0 || size > std::numeric_limits<GLint>::max())
			{
				reportBuildFailure("{} shader '{}' is empty or has an invalid source size", name, path.string());
				return false;
			}

			std::string source(static_cast<size_t>(size), '\0');
			if (!file.seekg(0) || !file.read(source.data(), static_cast<std::streamsize>(source.size())))
			{
				reportBuildFailure("Could not read {} shader '{}'", name, path.string());
				return false;
			}

			const gl::ResourceErrorScope errors;
			id = glad_glCreateShader(type);
			errors.requireSuccess("Shader allocation");
			if (!id)
			{
				reportBuildFailure("Could not create {} shader '{}'", name, path.string());
				return false;
			}

			const char* text = source.data();
			const auto length = static_cast<GLint>(source.size());
			glad_glShaderSource(id, 1, &text, &length);
			glad_glCompileShader(id);

			GLint compiled = GL_FALSE;
			glad_glGetShaderiv(id, GL_COMPILE_STATUS, &compiled);
			errors.requireSuccess("Shader source and compilation");
			if (compiled != GL_TRUE)
			{
				reportBuildFailure("Could not compile {} shader '{}': {}", name, path.string(),
								   getInfoLog(id, glGetShaderiv, glGetShaderInfoLog));
				return false;
			}
			return true;
		}
	};
}

Shader::Shader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath,
			   const std::filesystem::path& geometryPath)
{
	try
	{
		ShaderStage stages[] = {
			{ vertexPath, GL_VERTEX_SHADER, "vertex" },
			{ fragmentPath, GL_FRAGMENT_SHADER, "fragment" },
			{ geometryPath, GL_GEOMETRY_SHADER, "geometry" },
		};
		const size_t stageCount = geometryPath.empty() ? 2 : 3;
		for (size_t i = 0; i < stageCount; ++i)
		{
			if (!stages[i].compile())
				return;
		}

		Shader candidate;
		const gl::ResourceErrorScope errors;
		candidate.mShaderID = glad_glCreateProgram();
		errors.requireSuccess("Shader program allocation");
		if (!candidate.mShaderID)
		{
			reportBuildFailure("Could not create shader program for '{}' and '{}'{}",
							   vertexPath.string(), fragmentPath.string(),
							   geometryPath.empty() ? "" : " and '" + geometryPath.string() + "'");
			return;
		}
		for (size_t i = 0; i < stageCount; ++i)
			glad_glAttachShader(candidate.mShaderID, stages[i].id);
		errors.requireSuccess("Shader program attachment");

		glad_glLinkProgram(candidate.mShaderID);
		GLint linked = GL_FALSE;
		glad_glGetProgramiv(candidate.mShaderID, GL_LINK_STATUS, &linked);
		errors.requireSuccess("Shader program link");
		if (linked != GL_TRUE)
		{
			reportBuildFailure("Could not link shader program for '{}' and '{}'{}: {}",
							   vertexPath.string(), fragmentPath.string(),
							   geometryPath.empty() ? "" : " and '" + geometryPath.string() + "'",
							   getInfoLog(candidate.mShaderID, glGetProgramiv, glGetProgramInfoLog));
			return;
		}

		for (size_t i = 0; i < stageCount; ++i)
			glad_glDetachShader(candidate.mShaderID, stages[i].id);
		errors.requireSuccess("Shader program detachment");
		mShaderID = std::exchange(candidate.mShaderID, 0);
	}
	catch (const std::runtime_error& error)
	{
		reportBuildFailure("Could not acquire shader program for '{}' and '{}': {}",
						   vertexPath.string(), fragmentPath.string(), error.what());
	}
}

Shader::~Shader()
{
	deleteShader();
}

Shader::Shader(Shader&& other) noexcept
	: mShaderID(other.mShaderID)
	, mUniformLocationCache(std::move(other.mUniformLocationCache))
{
	// Make sure the other shader doesn't delete our program
	other.mShaderID = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept
{
	if (this != &other)
	{
		// Clean up our resources
		deleteShader();

		// Move resources from other
		mShaderID = other.mShaderID;
		mUniformLocationCache = std::move(other.mUniformLocationCache);

		// Make sure the other shader doesn't delete our program
		other.mShaderID = 0;
	}
	return *this;
}

void Shader::use() const
{
	GL_CHECK(glUseProgram(mShaderID));
}


void Shader::setBool(const std::string& name, bool value) const
{
	GL_CHECK(glUniform1i(getUniformLocation(name), static_cast<int>(value)));
}

void Shader::setInt(const std::string& name, int value) const
{
	GL_CHECK(glUniform1i(getUniformLocation(name), value));
}

void Shader::setFloat(const std::string& name, float value) const
{
	GL_CHECK(glUniform1f(getUniformLocation(name), value));
}

void Shader::setVec2(const std::string& name, const glm::vec2& value) const
{
	GL_CHECK(glUniform2fv(getUniformLocation(name), 1, &value[0]));
}

void Shader::setVec3(const std::string& name, const glm::vec3& value) const
{
	GL_CHECK(glUniform3fv(getUniformLocation(name), 1, &value[0]));
}

void Shader::setVec4(const std::string& name, const glm::vec4& value) const
{
	GL_CHECK(glUniform4fv(getUniformLocation(name), 1, &value[0]));
}

void Shader::setMat4(const std::string& name, const glm::mat4& value) const
{
	GL_CHECK(glUniformMatrix4fv(getUniformLocation(name), 1, GL_FALSE, &value[0][0]));
}

void Shader::setMat3(const std::string& name, const glm::mat3& value) const
{
	GL_CHECK(glUniformMatrix3fv(getUniformLocation(name), 1, GL_FALSE, &value[0][0]));
}


void Shader::deleteShader()
{
	if (mShaderID != 0)
	{
		LOG_DEBUG(logging::gGraphicsLogger, "Deleting shader program (ID: {})", mShaderID);
		GL_CHECK(glDeleteProgram(mShaderID));
		mShaderID = 0;
	}
}

int Shader::getUniformLocation(const std::string& name) const
{
	// Try to find in the cache first for performance
	auto it = mUniformLocationCache.find(name);
	if (it != mUniformLocationCache.end())
	{
		return it->second;
	}

	// Not found in cache, query OpenGL
	int location = glGetUniformLocation(mShaderID, name.c_str());

	if (location == -1)
	{
		LOG_WARN(logging::gGraphicsLogger, "Uniform '{}' not found in shader program (ID: {})", name, mShaderID);
	}

	// Cache the result (even if -1, to avoid repeated lookups for non-existent uniforms)
	mUniformLocationCache[name] = location;
	return location;
}
