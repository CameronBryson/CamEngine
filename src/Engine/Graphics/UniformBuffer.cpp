#include "pch.hpp"
#include "UniformBuffer.hpp"
#include <stdexcept>
#include "platform.hpp"
#include "OpenGLUtil.hpp"
#include "Engine/Util/Logging.hpp"

UniformBuffer::UniformBuffer(unsigned int size, unsigned int binding) : mSize(size), mBinding(binding)
{
	if (!size)
		throw std::runtime_error("Cannot allocate an empty uniform buffer");

	const gl::ResourceErrorScope errors;
	glad_glGenBuffers(1, &mRendererID);
	try
	{
		errors.requireSuccess("Uniform buffer allocation");
		if (!mRendererID)
			throw std::runtime_error("Could not allocate a uniform buffer name");
		glad_glBindBuffer(GL_UNIFORM_BUFFER, mRendererID);
		errors.requireSuccess("Uniform buffer binding");
		glad_glBufferData(GL_UNIFORM_BUFFER, size, nullptr, GL_DYNAMIC_DRAW);
		errors.requireSuccess("Uniform buffer storage");
		glad_glBindBufferBase(GL_UNIFORM_BUFFER, binding, mRendererID);
		glad_glBindBuffer(GL_UNIFORM_BUFFER, 0);
		errors.requireSuccess("Uniform buffer indexed binding");
	}
	catch (const std::runtime_error& error)
	{
		if (mRendererID)
			glad_glDeleteBuffers(1, &mRendererID);
		throw std::runtime_error(fmt::format("UBO binding {} ({} bytes): {}", binding, size, error.what()));
	}
	catch (...)
	{
		glad_glDeleteBuffers(1, &mRendererID);
		throw;
	}
	LOG_TRACE(logging::gGraphicsLogger, "UniformBuffer created (ID: {}, Size: {}, Binding: {}).", mRendererID, mSize, mBinding);
}

UniformBuffer::~UniformBuffer()
{
	if (mRendererID != 0)
	{
		LOG_TRACE(logging::gGraphicsLogger, "Deleting UniformBuffer (ID: {}).", mRendererID);
		GL_CHECK(glDeleteBuffers(1, &mRendererID));
		mRendererID = 0; // Ensure ID is zeroed after deletion
	}
}

// Move constructor
UniformBuffer::UniformBuffer(UniformBuffer&& other) noexcept
	: mRendererID(other.mRendererID),
	mSize(other.mSize),
	mBinding(other.mBinding)
{
	// Invalidate other object
	other.mRendererID = 0;
	other.mSize = 0;
	other.mBinding = 0;
	LOG_TRACE(logging::gGraphicsLogger, "UniformBuffer move constructed (New ID: {}).", mRendererID);
}

// Move assignment operator
UniformBuffer& UniformBuffer::operator=(UniformBuffer&& other) noexcept
{
	if (this != &other)
	{
		// Clean up existing resource
		if (mRendererID != 0)
		{
			GL_CHECK(glDeleteBuffers(1, &mRendererID));
		}

		// Move resources from other
		mRendererID = other.mRendererID;
		mSize = other.mSize;
		mBinding = other.mBinding;

		// Invalidate other object
		other.mRendererID = 0;
		other.mSize = 0;
		other.mBinding = 0;
		LOG_TRACE(logging::gGraphicsLogger, "UniformBuffer move assigned (New ID: {}).", mRendererID);
	}
	return *this;
}

void UniformBuffer::setData(const void* data, unsigned int size, unsigned int offset)
{
	if (mRendererID == 0)
	{
		LOG_ERROR(logging::gGraphicsLogger, "Attempted to set data on invalid UniformBuffer.");
		return;
	}
	if (data == nullptr)
	{
		LOG_WARN(logging::gGraphicsLogger, "Attempted to set null data on UniformBuffer (ID: {}).", mRendererID);
		// Depending on use case, this might be valid or an error.
		// return; // Or proceed if setting null data is intended.
	}
	if (offset + size > mSize)
	{
		LOG_ERROR(logging::gGraphicsLogger, "UniformBuffer::setData out of bounds (Offset: {}, Size: {}, Buffer Size: {}).", offset, size, mSize);
		// Option 1: Throw an exception
		// throw std::out_of_range("UniformBuffer::setData out of bounds");
		// Option 2: Clamp the size (may hide errors)
		// size = mSize - offset;
		// if (size <= 0) return;
		// Option 3: Just return and log
		return;
	}

	GL_CHECK(glBindBuffer(GL_UNIFORM_BUFFER, mRendererID));
	// Update the subrange [offset, offset+size] in the UBO
	GL_CHECK(glBufferSubData(GL_UNIFORM_BUFFER, offset, size, data));
	GL_CHECK(glBindBuffer(GL_UNIFORM_BUFFER, 0));
	// LOG_TRACE(logging::gGraphicsLogger, "Set data for UniformBuffer (ID: {}, Size: {}, Offset: {}).", mRendererID, size, offset); // Can be verbose
}
