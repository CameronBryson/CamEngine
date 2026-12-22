#include "pch.hpp"
#include "CaptureWriter.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <array>
#include <memory>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace capture
{
	namespace fs = std::filesystem;
	namespace
	{
		// For a perspective projection, -P[2][2] - z_ndc is proportional
		// to inverse eye distance. The constant cancels when normalizing.
		bool visualizeDepth(Image& image, float projectionZ)
		{
			const size_t count = image.pixels.size() / sizeof(float);
			std::vector<float> distances(count, 0.f);
			std::vector<float> visible;
			visible.reserve(count);
			for (size_t i = 0; i < count; ++i)
			{
				float z;
				std::memcpy(&z, image.pixels.data() + i * sizeof(float), sizeof(float));
				if (z >= 0.f && z < 1.f)
				{
					distances[i] = -std::log2(std::max(1e-8f, -projectionZ - (2.f * z - 1.f)));
					visible.push_back(distances[i]);
				}
			}
			if (visible.empty())
				return false;

			// Ignore isolated outliers so a distant wall or a close leaf
			// doesn't push most of the scene into a single shade.
			auto percentile = [&](size_t index) {
				auto it = visible.begin() + index;
				std::nth_element(visible.begin(), it, visible.end());
				return *it;
			};
			const size_t trim = visible.size() / 100;
			const float nearZ = percentile(trim);
			const float farZ = percentile(visible.size() - 1 - trim);
			for (size_t i = 0; i < count; ++i)
			{
				float z;
				std::memcpy(&z, image.pixels.data() + i * sizeof(float), sizeof(float));
				const float t = std::clamp((distances[i] - nearZ) / std::max(.001f, farZ - nearZ), 0.f, 1.f);
				image.pixels[i] = z >= 0.f && z < 1.f ? uint8_t(245.5f - 221.f * t) : 0;
			}
			image.pixels.resize(count);
			return true;
		}

		void writeImage(const fs::path& folder, Image& image, float projectionZ)
		{
			const char* file = nullptr;
			int channels = 3;
			switch (image.pass)
			{
			case Pass::Final:
				file = "final.png";
				break;
			case Pass::Normals:
				// The G-buffer already maps signed world normals to [0,1].
				file = "normals.png";
				break;
			case Pass::Albedo:
			{
				file = "albedo.png";
				std::array<uint8_t, 256> srgb{};
				for (int i = 0; i < 256; ++i)
				{
					const float x = i / 255.f;
					const float value = x <= .0031308f ? 12.92f * x : 1.055f * std::pow(x, 1.f / 2.4f) - .055f;
					srgb[i] = uint8_t(value * 255.f + .5f);
				}
				for (auto& v : image.pixels)
					v = srgb[v];
				break;
			}
			case Pass::Depth:
				file = "depth.png";
				channels = 1;
				if (!visualizeDepth(image, projectionZ))
					return;
				break;
			case Pass::Occlusion:
				file = "ambient_occlusion.png";
				channels = 1;
				// Emphasize contact shading in the final bilateral blur.
				for (auto& v : image.pixels)
					v = uint8_t((v * v * v + 32512) / 65025);
				break;
			}
			if (image.pass != Pass::Final && std::equal(image.pixels.begin() + channels, image.pixels.end(), image.pixels.begin()))
				return;

			const size_t stride = size_t(image.width) * channels;
			for (int y = 0; y < image.height / 2; ++y)
			{
				auto row = image.pixels.begin() + stride * y;
				std::swap_ranges(row, row + stride, image.pixels.end() - stride * (y + 1));
			}
			int length = 0;
			std::unique_ptr<unsigned char, decltype(&std::free)> encoded(
				stbi_write_png_to_mem(image.pixels.data(), 0, image.width, image.height, channels, &length), std::free);
			if (!encoded)
				throw std::runtime_error("PNG encoding failed");
			std::ofstream stream;
			stream.exceptions(std::ios::badbit | std::ios::failbit);
			stream.open(folder / file, std::ios::binary);
			stream.write(reinterpret_cast<char*>(encoded.get()), length);
			stream.close();
		}
	}

	fs::path writeArchive(Archive archive)
	{
		const auto now = std::chrono::system_clock::now();
		const auto stamp = std::chrono::system_clock::to_time_t(now);
		std::tm local{};
		localtime_s(&local, &stamp);
		const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
		char date[32]{};
		std::strftime(date, sizeof(date), "%Y-%m-%d_%H-%M-%S", &local);
		const auto base = std::format("{}-{:03}_f{:06}", date, ms, archive.frame);
		fs::create_directories(archive.root);
		fs::path folder, partial;
		for (int i = 0; ; ++i)
		{
			folder = archive.root / (i ? base + "_" + std::to_string(i) : base);
			partial = folder;
			partial += ".partial";
			if (!fs::exists(folder) && !fs::exists(partial) && fs::create_directory(partial))
				break;
		}
		for (auto& image : archive.images)
			writeImage(partial, image, archive.projectionZ);
		fs::rename(partial, folder);
		return folder;
	}
}
