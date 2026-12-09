#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <glm/fwd.hpp>
#include "platform.hpp"
/**
 * @brief Represents an OpenGL shader program
 *
 * Handles the compilation, linking and usage of OpenGL shader programs.
 * Supports vertex and fragment shaders with an optional geometry stage.
 * Provides utility functions to set uniform values.
 */
class Shader
{
public:
	/**
	 * @brief Builds a program from files. A failed build leaves the program ID zero.
	 */
	Shader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath,
		   const std::filesystem::path& geometryPath = {});

	/**
	 * @brief Destructor cleans up OpenGL resources
	 */
	~Shader();

	// Delete copy constructor and assignment operator to prevent double-deletion of OpenGL resources
	Shader(const Shader&) = delete;
	Shader& operator=(const Shader&) = delete;

	// Allow move semantics for efficient container usage
	Shader(Shader&& other) noexcept;
	Shader& operator=(Shader&& other) noexcept;

	/**
	 * @brief Activates the shader program for rendering
	 */
	void use() const;


	/**
	 * @brief Set a boolean uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Boolean value to set
	 */
	void setBool(const std::string& name, bool value) const;

	/**
	 * @brief Set an integer uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Integer value to set
	 */
	void setInt(const std::string& name, int value) const;

	/**
	 * @brief Set a float uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Float value to set
	 */
	void setFloat(const std::string& name, float value) const;

	/**
	 * @brief Set a 2D vector uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Vector to set
	 */
	void setVec2(const std::string& name, const glm::vec2& value) const;

	/**
	 * @brief Set a 3D vector uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Vector to set
	 */
	void setVec3(const std::string& name, const glm::vec3& value) const;

	/**
	 * @brief Set a 4D vector uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Vector to set
	 */
	void setVec4(const std::string& name, const glm::vec4& value) const;

	/**
	 * @brief Set a 4x4 matrix uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Matrix to set
	 */
	void setMat4(const std::string& name, const glm::mat4& value) const;

	/**
	 * @brief Set a 3x3 matrix uniform value
	 *
	 * @param name Name of the uniform in the shader
	 * @param value Matrix to set
	 */
	void setMat3(const std::string& name, const glm::mat3& value) const;

	/**
	 * @brief Gets the OpenGL shader program ID
	 *
	 * @return Unsigned int representing the shader program ID
	 */
	unsigned int getID() const { return mShaderID; }


	bool isCompiled() const { return mShaderID != 0; }

private:
	Shader() = default;
	void deleteShader();

	/**
	 * @brief Gets cached location of a uniform
	 *
	 * @param name Uniform name
	 * @return Uniform location
	 */
	int getUniformLocation(const std::string& name) const;

private:
	GLuint mShaderID = 0;
	mutable std::unordered_map<std::string, int> mUniformLocationCache;
};
