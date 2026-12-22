#include "pch.hpp"
#include "VertexArray.hpp"
#include "IndexBuffer.hpp"
#include "Engine/Util/platform.hpp"
#include "Engine/Graphics/Vertex.hpp"
#include "VertexBuffer.hpp"
#include "OpenGLUtil.hpp"
#include <stdexcept>

VertexArray::VertexArray(VertexBuffer vertexBuffer, IndexBuffer indexBuffer) : mVertexBuffer(std::move(vertexBuffer)), mIndexBuffer(std::move(indexBuffer))
{
	const gl::ResourceErrorScope errors;
	mVAO = 0;
	glad_glCreateVertexArrays(1, &mVAO);
	try
	{
		errors.requireSuccess("Mesh vertex array allocation");
		if (!mVAO)
			throw std::runtime_error("Could not allocate a mesh vertex array");
		glad_glVertexArrayVertexBuffer(mVAO, 0, mVertexBuffer.getID(), 0, sizeof(Vertex));
		glad_glVertexArrayElementBuffer(mVAO, mIndexBuffer.getID());
		const auto attribute = [this](GLuint index, GLint components, GLuint offset) {
			glad_glEnableVertexArrayAttrib(mVAO, index);
			glad_glVertexArrayAttribFormat(mVAO, index, components, GL_FLOAT, GL_FALSE, offset);
			glad_glVertexArrayAttribBinding(mVAO, index, 0);
		};
		attribute(0, 3, offsetof(Vertex, position));
		attribute(1, 3, offsetof(Vertex, normal));
		attribute(2, 2, offsetof(Vertex, texture_coordinates));
		attribute(3, 3, offsetof(Vertex, tangent));
		attribute(4, 3, offsetof(Vertex, bitangent));
		errors.requireSuccess("Mesh vertex array setup");
	}
	catch (...)
	{
		glad_glDeleteVertexArrays(1, &mVAO);
		throw;
	}
}

VertexArray::~VertexArray()
{
	GL_CHECK(glDeleteVertexArrays(1, &mVAO));
}

VertexArray::VertexArray(VertexArray&& other) noexcept
	: mVAO(other.mVAO),
	mVertexBuffer(std::move(other.mVertexBuffer)),
	mIndexBuffer(std::move(other.mIndexBuffer))
{
	// Invalidate the other object's VAO handle
	other.mVAO = 0;
}

VertexArray& VertexArray::operator=(VertexArray&& other) noexcept
{
	if (this != &other)
	{
		// Delete our current VAO
		if (mVAO != 0)
		{
			GL_CHECK(glDeleteVertexArrays(1, &mVAO));
		}

		// Move resources from other to this
		mVAO = other.mVAO;
		mVertexBuffer = std::move(other.mVertexBuffer);
		mIndexBuffer = std::move(other.mIndexBuffer);

		// Invalidate the other object's VAO handle
		other.mVAO = 0;
	}
	return *this;
}

void VertexArray::bind() const
{
	GL_CHECK(glBindVertexArray(mVAO));
}

void VertexArray::unbind() const
{
	GL_CHECK(glBindVertexArray(0));
}

const VertexBuffer& VertexArray::getVertexBuffer() const
{
	return mVertexBuffer;
}


const IndexBuffer& VertexArray::getIndexBuffer() const
{
	return mIndexBuffer;
}
