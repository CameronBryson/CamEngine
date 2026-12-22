#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace capture
{
	enum class Pass { Final, Albedo, Normals, Depth, Occlusion };

	struct Image
	{
		Pass pass;
		int width, height;
		std::vector<uint8_t> pixels; // OpenGL bottom row first
	};

	struct Archive
	{
		std::filesystem::path root;
		uint64_t frame = 0;
		float projectionZ = -1.f;
		std::vector<Image> images;
	};

	std::filesystem::path writeArchive(Archive archive);
}
