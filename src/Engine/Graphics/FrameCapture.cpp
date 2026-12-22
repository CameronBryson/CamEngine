#include "pch.hpp"
#include "FrameCapture.hpp"
#include "Engine/Util/AppPaths.hpp"
#include "FrameBuffer.hpp"
#include "Texture.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>

namespace
{
	std::filesystem::path screenshotDirectory()
	{
		namespace fs = std::filesystem;
		if (const auto* path = _wgetenv(L"CAMENGINE_SCREENSHOT_DIR"); path && *path)
			return fs::absolute(path);

		// Locate the checkout from the executable, independent of the launch directory.
		auto dir = appPaths().assets.parent_path();
		while (dir.has_relative_path())
		{
			if (dir.filename() == "build" && fs::is_regular_file(dir.parent_path() / "premake5.lua"))
				return dir.parent_path() / "screenshots";
			dir = dir.parent_path();
		}
		return fs::current_path() / "screenshots";
	}

	// Restore pack state even if a read fails. Read-buffer selection belongs
	// to the framebuffer, so restore GL_BACK's previous selector on FBO zero.
	struct PackState
	{
		static constexpr GLenum keys[] = { GL_PACK_ALIGNMENT, GL_PACK_ROW_LENGTH, GL_PACK_IMAGE_HEIGHT,
			GL_PACK_SKIP_ROWS, GL_PACK_SKIP_PIXELS, GL_PACK_SKIP_IMAGES, GL_PACK_SWAP_BYTES };
		GLint values[std::size(keys)]{}, buffer{}, fbo{}, selector{};
		bool window;

		PackState(GLuint target, bool back) : window(back)
		{
			glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &buffer);
			glBindBuffer(GL_PIXEL_PACK_BUFFER, target);
			for (size_t i = 0; i < std::size(keys); ++i)
			{
				glGetIntegerv(keys[i], &values[i]);
				glPixelStorei(keys[i], i == 0 ? 1 : 0);
			}
			if (window)
			{
				glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &fbo);
				glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
				glGetIntegerv(GL_READ_BUFFER, &selector);
				glReadBuffer(GL_BACK);
			}
		}
		~PackState()
		{
			if (window)
			{
				glReadBuffer(selector);
				glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
			}
			for (size_t i = 0; i < std::size(keys); ++i)
				glPixelStorei(keys[i], values[i]);
			glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
		}
	};
}

FrameCapture::~FrameCapture()
{
	drain();
}

void FrameCapture::request()
{
	if (!busy())
	{
		pending = true;
		message = "Capture queued";
	}
}

void FrameCapture::beginFrame()
{
	++frame;
	if (fence || writer.valid())
		poll(false);
	if (!pending)
		return;
	int w, h;
	glfwGetFramebufferSize(glfwGetCurrentContext(), &w, &h);
	if (w <= 0 || h <= 0)
		return;
	pending = false;
	try
	{
		archive.root = screenshotDirectory();
		archive.frame = frame;
		recording = true;
		message = "Capturing frame...";
	}
	catch (const std::exception& error) { fail(error); }
}

void FrameCapture::geometry(const FrameBuffer& target, float projectionZ)
{
	if (!recording)
		return;
	archive.projectionZ = projectionZ;
	enqueue(capture::Pass::Albedo, &target.getColorAttachment(0));
	enqueue(capture::Pass::Normals, &target.getColorAttachment(1));
	enqueue(capture::Pass::Depth, &target.getDepthAttachment());
}

void FrameCapture::occlusion(const FrameBuffer& target)
{
	if (recording)
		enqueue(capture::Pass::Occlusion, &target.getColorAttachment());
}

void FrameCapture::enqueue(capture::Pass pass, const Texture* texture)
{
	if (!recording)
		return;
	try
	{
		int w, h;
		if (texture)
		{
			w = texture->getWidth();
			h = texture->getHeight();
		}
		else
			glfwGetFramebufferSize(glfwGetCurrentContext(), &w, &h);

		// Read only visible channels. Material values packed in alpha must
		// never become transparency in an exported image.
		const bool depth = pass == capture::Pass::Depth;
		const bool ao = pass == capture::Pass::Occlusion;
		const GLenum layout = depth ? GL_DEPTH_COMPONENT : ao ? GL_RED : GL_RGB;
		const GLenum type = depth ? GL_FLOAT : GL_UNSIGNED_BYTE;
		const int pixelSize = depth ? 4 : ao ? 1 : 3;
		constexpr size_t budget = 1024ull * 1024 * 1024;
		if (w <= 0 || h <= 0 || size_t(w) * h > (budget - bytes) / pixelSize)
			throw std::runtime_error("Invalid dimensions or capture exceeds 1 GiB readback limit");
		const int size = w * h * pixelSize;
		bytes += size;
		archive.images.push_back({ pass, w, h, {} });
		auto& transfer = transfers.emplace_back(Transfer{ 0, size });
		glCreateBuffers(1, &transfer.buffer);
		glNamedBufferData(transfer.buffer, size, nullptr, GL_STREAM_READ);
		if (!transfer.buffer || glGetError() != GL_NO_ERROR)
			throw std::runtime_error("Could not allocate screenshot buffer");
		PackState pack(transfer.buffer, !texture);
		if (texture)
			glGetTextureImage(texture->getTextureID(), 0, layout, type, size, nullptr);
		else
			glReadPixels(0, 0, w, h, layout, type, nullptr);
		if (glGetError() != GL_NO_ERROR)
			throw std::runtime_error("Screenshot readback failed");
	}
	catch (const std::exception& error) { fail(error); }
}

void FrameCapture::finishFrame()
{
	enqueue(capture::Pass::Final);
	if (!recording)
		return;
	recording = false;
	fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
	if (!fence)
		fail(std::runtime_error("Could not fence screenshot"));
	else
		message = "Saving screenshot...";
}

void FrameCapture::release()
{
	if (fence)
		glDeleteSync(fence);
	fence = nullptr;
	for (auto transfer : transfers)
		glDeleteBuffers(1, &transfer.buffer);
	transfers.clear();
	bytes = 0;
}

void FrameCapture::drain()
{
	if (recording)
		release();
	recording = false;
	poll(true);
}

void FrameCapture::poll(bool wait)
{
	try
	{
		if (fence)
		{
			const auto result = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, wait ? GL_TIMEOUT_IGNORED : 0);
			if (result == GL_TIMEOUT_EXPIRED)
				return;
			if (result == GL_WAIT_FAILED)
				throw std::runtime_error("Screenshot fence failed");
			for (size_t i = 0; i < transfers.size(); ++i)
			{
				const auto& transfer = transfers[i];
				auto& pixels = archive.images[i].pixels;
				pixels.resize(transfer.size);
				glGetNamedBufferSubData(transfer.buffer, 0, transfer.size, pixels.data());
				if (glGetError() != GL_NO_ERROR)
					throw std::runtime_error("Screenshot buffer download failed");
			}
			release();
			writer = std::async(std::launch::async, capture::writeArchive, std::move(archive));
			archive = {};
		}
		if (writer.valid() && (wait || writer.wait_for(std::chrono::seconds(0)) == std::future_status::ready))
		{
			const auto path = writer.get().u8string();
			message = "Saved " + std::string(path.begin(), path.end());
			std::cout << message << '\n';
		}
	}
	catch (const std::exception& error) { fail(error); }
}

void FrameCapture::fail(const std::exception& error)
{
	recording = false;
	release();
	archive = {};
	message = "Capture failed: " + std::string(error.what());
	std::cerr << message << '\n';
}
