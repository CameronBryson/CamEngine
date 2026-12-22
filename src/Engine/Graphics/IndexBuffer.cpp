#include "pch.hpp"
#include "IndexBuffer.hpp"
#include "OpenGLUtil.hpp" 

IndexBuffer::IndexBuffer(const std::vector<unsigned>& indices)
	// The element binding belongs to a VAO. Upload before installing that binding.
	: mEBO(gl::uploadStaticBuffer(GL_COPY_WRITE_BUFFER, GL_COPY_WRITE_BUFFER_BINDING, indices.size() * sizeof(unsigned),
								  indices.data(), "Mesh index upload")),
	  mCount(indices.size())
{
}

IndexBuffer::~IndexBuffer()
{
	GL_CHECK(glDeleteBuffers(1, &mEBO));
}

IndexBuffer::IndexBuffer(IndexBuffer&& other) noexcept
	: mEBO(other.mEBO), mCount(other.mCount)
{
	// Set the other's ID to 0 to prevent double deletion
	other.mEBO = 0;
	other.mCount = 0;
}

IndexBuffer& IndexBuffer::operator=(IndexBuffer&& other) noexcept
{
	if (this != &other)
	{
		// Clean up existing resources
		GL_CHECK(glDeleteBuffers(1, &mEBO));

		// Transfer ownership
		mEBO = other.mEBO;
		mCount = other.mCount;
		other.mEBO = 0;
		other.mCount = 0;
	}
	return *this;
}

void IndexBuffer::bind() const
{
	GL_CHECK(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mEBO));
}

void IndexBuffer::unbind()
{
	GL_CHECK(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
}

size_t IndexBuffer::getCount() const
{
	return mCount;
}
