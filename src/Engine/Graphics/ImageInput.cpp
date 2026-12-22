#include "pch.hpp"
#include "ImageInput.hpp"

#include <charconv>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace
{
	std::string_view readLine(std::string_view& bytes)
	{
		const auto newline = bytes.find('\n');
		if (newline == std::string_view::npos)
			throw std::runtime_error("Truncated HDR header");
		if (newline >= 1024)
			throw std::runtime_error("HDR header line exceeds stb's input range");
		const auto line = bytes.substr(0, newline);
		if (line.find('\0') != std::string_view::npos)
			throw std::runtime_error("HDR header contains an embedded NUL");
		bytes.remove_prefix(newline + 1);
		return line;
	}

	int readDimension(std::string_view& resolution, std::string_view axis)
	{
		if (!resolution.starts_with(axis))
			throw std::runtime_error("Unsupported HDR resolution layout");
		resolution.remove_prefix(axis.size());
		const auto digit = resolution.find_first_not_of(' ');
		if (digit == std::string_view::npos)
			throw std::runtime_error("Missing HDR dimension");
		resolution.remove_prefix(digit);
		int size = 0;
		const auto [end, error] = std::from_chars(resolution.data(), resolution.data() + resolution.size(), size);
		if (error != std::errc{} || size <= 0)
			throw std::runtime_error("Invalid HDR dimension");
		resolution.remove_prefix(end - resolution.data());
		return size;
	}

	std::string_view take(std::string_view& bytes, size_t count)
	{
		if (count > bytes.size())
			throw std::runtime_error("Truncated HDR pixel data");
		const auto chunk = bytes.substr(0, count);
		bytes.remove_prefix(count);
		return chunk;
	}

	bool isRle(std::string_view prefix)
	{
		return prefix.size() >= 4 && prefix[0] == 2 && prefix[1] == 2 && !(static_cast<unsigned char>(prefix[2]) & 0x80);
	}
}

std::vector<unsigned char> image_input::readFile(const std::string& path)
{
	std::ifstream input(path, std::ios::binary | std::ios::ate);
	if (!input)
		throw std::runtime_error("Could not open image file");
	const auto size = input.tellg();
	if (size <= 0 || size > std::numeric_limits<int>::max())
		throw std::runtime_error("Image file length is outside stb's input range");
	std::vector<unsigned char> bytes(static_cast<size_t>(size));
	input.seekg(0);
	if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
		throw std::runtime_error("Could not read the complete image file");
	validateHdr({ reinterpret_cast<const char*>(bytes.data()), bytes.size() });
	return bytes;
}

void image_input::validateHdr(std::string_view bytes)
{
	if (!bytes.starts_with("#?RADIANCE\n") && !bytes.starts_with("#?RGBE\n"))
		return;

	// stb's HDR decoder can return data after ignored short reads. Check the
	// flat or scanline-RLE payload before giving the same bytes to the decoder.
	readLine(bytes);
	while (!readLine(bytes).empty()) {}
	auto resolution = readLine(bytes);
	const int height = readDimension(resolution, "-Y ");
	const auto axis = resolution.find_first_not_of(' ');
	if (axis == std::string_view::npos)
		throw std::runtime_error("Missing HDR width");
	resolution.remove_prefix(axis);
	const int width = readDimension(resolution, "+X ");

	if (width < 8 || width >= 32768 || !isRle(bytes.substr(0, 4)))
	{
		if (static_cast<size_t>(height) > bytes.size() / 4 / static_cast<size_t>(width))
			throw std::runtime_error("Truncated HDR pixel data");
		return;
	}

	for (int row = 0; row < height; ++row)
	{
		const auto prefix = take(bytes, 4);
		const int rowWidth = (static_cast<unsigned char>(prefix[2]) << 8) | static_cast<unsigned char>(prefix[3]);
		if (!isRle(prefix) || rowWidth != width)
			throw std::runtime_error("Invalid HDR scanline header");
		for (int channel = 0; channel < 4; ++channel)
		{
			for (int remaining = width; remaining > 0;)
			{
				const auto packet = static_cast<unsigned char>(take(bytes, 1).front());
				const bool run = packet > 128;
				const int count = run ? packet - 128 : packet;
				if (count == 0 || count > remaining)
					throw std::runtime_error("Invalid HDR scanline packet length");
				take(bytes, run ? 1 : count);
				remaining -= count;
			}
		}
	}
}
