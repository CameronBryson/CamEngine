#pragma once

#include "CaptureWriter.hpp"
#include "Engine/Util/platform.hpp"
#include <future>

class FrameBuffer;
class Texture;

class FrameCapture
{
public:
	~FrameCapture();
	void request();
	void beginFrame();
	void finishFrame();
	void drain();
	bool busy() const { return pending || recording || fence || writer.valid(); }
	const std::string& status() const { return message; }
	void geometry(const FrameBuffer& target, float projectionZ);
	void occlusion(const FrameBuffer& target);

private:
	void enqueue(capture::Pass pass, const Texture* texture = nullptr);
	void poll(bool wait);
	void release();
	void fail(const std::exception& error);

	bool pending = false, recording = false;
	uint64_t frame = 0;
	size_t bytes = 0;
	struct Transfer { GLuint buffer; int size; };
	std::vector<Transfer> transfers;
	GLsync fence = nullptr;
	capture::Archive archive;
	std::future<std::filesystem::path> writer;
	std::string message;
};
