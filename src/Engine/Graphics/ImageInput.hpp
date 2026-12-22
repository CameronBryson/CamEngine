#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace image_input
{
	std::vector<unsigned char> readFile(const std::string& path);
	void validateHdr(std::string_view bytes);
}
