#include "pch.hpp"
#include "Verification.hpp"
#include "Bindings/stb_image.h"
#include "Engine/Graphics/ImageInput.hpp"

#include <memory>

std::vector<ImagePair> imagePairs(const std::filesystem::path& root)
{
	const auto asset = [&](const char* name) {
		const auto bytes = image_input::readFile((root / "assets" / name).string());
		return std::string(bytes.begin(), bytes.end());
	};
	std::vector<ImagePair> pairs;
	const auto pair = [&](const char* name, const std::string& bytes, size_t missing) {
		pairs.push_back({ name, bytes, bytes.substr(0, bytes.size() - missing) });
	};
	// Two 4-pixel BGR rows. The first is red and the second green, bottom up.
	const std::string row = std::string("\0\0\xff\0\0\xff\0\0\xff\0\0\xff", 12);
	const std::string pixels = row + std::string("\0\xff\0\0\xff\0\0\xff\0\0\xff\0", 12);
	std::string tga(18, '\0');
	tga[2] = 2;
	tga[12] = 4;
	tga[14] = 2;
	tga[16] = 24;
	pair("tga", tga + pixels, 12);
	tga[2] = 10;
	pair("rle-tga", tga + std::string("\x83\0\0\xff\x83\0\xff\0", 8), 1);
	std::string bmp(54, '\0');
	bmp[0] = 'B';
	bmp[1] = 'M';
	bmp[2] = 78;
	bmp[10] = 54;
	bmp[14] = 40;
	bmp[18] = 4;
	bmp[22] = 2;
	bmp[26] = 1;
	bmp[28] = 24;
	bmp[34] = 24;
	pair("bmp", bmp + pixels, 12);
	const auto jpeg = asset("Helmet/Default_albedo.jpg");
	pair("jpeg", jpeg, jpeg.size() - jpeg.size() * 9 / 10);
	pair("png", asset("Sponza/white.png"), 16);
	pair("hdr", "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 2\n" + std::string("\x80\x40\x20\x81\x80\x40\x20\x81", 8), 1);
	return pairs;
}

std::vector<RejectedImage> unsupportedImages()
{
	const auto psdHeader = [](unsigned channels, unsigned depth, unsigned compression) {
		std::string out("8BPS\0\x01", 6);
		out += std::string(6, '\0');
		out.push_back(static_cast<char>((channels >> 8) & 0xff));
		out.push_back(static_cast<char>(channels & 0xff));
		out += std::string("\0\0\0\x02\0\0\0\x04", 8); // h=2, w=4
		out.push_back(static_cast<char>((depth >> 8) & 0xff));
		out.push_back(static_cast<char>(depth & 0xff));
		out += std::string("\0\x03", 2); // RGB
		out += std::string(12, '\0'); // color mode, image resources, layer/mask lengths
		out.push_back(static_cast<char>((compression >> 8) & 0xff));
		out.push_back(static_cast<char>(compression & 0xff));
		return out;
	};
	const std::string rleRowCounts("\0\x02\0\x02\0\x02\0\x02\0\x02\0\x02", 12);
	const std::string rle16Red("\xf9\xff\xf9\xff\xf9\x00\xf9\x00\xf9\x00\xf9\x00", 12);
	const std::string rle8Red("\xfd\xff\xfd\xff\xfd\x00\xfd\x00\xfd\x00\xfd\x00", 12);
	std::string raw16Red;
	for (int i = 0; i < 8; ++i)
		raw16Red += std::string("\xff\xff", 2);
	for (int i = 0; i < 16; ++i)
		raw16Red += std::string("\x00\x00", 2);
	const std::string bgrRow("\0\0\xff\0\0\xff\0\0\xff\0\0\xff", 12);
	const std::string bgrPixels = bgrRow + std::string("\0\xff\0\0\xff\0\0\xff\0\0\xff\0", 12);

	return {
		{ "psd-16-rle-complete", psdHeader(3, 16, 1) + rleRowCounts + rle16Red },
		{ "psd-16-rle-truncated", psdHeader(3, 16, 1) + rleRowCounts + rle16Red.substr(0, 6) },
		{ "psd-16-raw-complete", psdHeader(3, 16, 0) + raw16Red },
		{ "psd-8-rle-complete", psdHeader(3, 8, 1) + rleRowCounts + rle8Red },
		{ "psd-8-rle-truncated", psdHeader(3, 8, 1) + rleRowCounts + rle8Red.substr(0, 6) },
		{ "psd-0ch-nopixels", psdHeader(0, 8, 0) },
		{ "pic-complete", std::string("\x53\x80\xf6\x34", 4) + std::string(84, '\0') +
			std::string("PICT\0\x04\0\x02", 8) + std::string(8, '\0') + std::string("\0\x08\0\xe0", 4) + bgrPixels },
		{ "pic-0ch-nopixels", std::string("\x53\x80\xf6\x34", 4) + std::string(84, '\0') +
			std::string("PICT\0\x04\0\x02", 8) + std::string(8, '\0') + std::string("\0\x08\0\x00\x00", 5) },
		{ "gif-complete", std::string("\x47\x49\x46\x38\x39\x61\x01\x00\x01\x00\x80\x00\x00\xff\x00\x00\x00\x00\x00\x2c\x00\x00\x00\x00\x01\x00\x01\x00\x00\x02\x02\x44\x01\x00\x3b", 35) },
		{ "gif-missing-trailer", std::string("\x47\x49\x46\x38\x39\x61\x01\x00\x01\x00\x80\x00\x00\xff\x00\x00\x00\x00\x00\x2c\x00\x00\x00\x00\x01\x00\x01\x00\x00\x02\x02\x44\x01\x00", 34) },
		{ "pnm-ppm", "P6\n4 2\n255\n" + bgrPixels },
		{ "pnm-pgm", std::string("P5\n2 2\n255\n\xff\xff\xff\xff", 14) },
	};
}

void verifyImageInputs(const std::filesystem::path& root)
{
	const auto decodeCheck = [&](std::string_view name, std::string_view input, bool complete) {
		const auto* bytes = reinterpret_cast<const stbi_uc*>(input.data());
		const auto size = static_cast<int>(input.size());
		int w = 0, h = 0, channels = 0, fw = 0, fh = 0;
		stbi_set_flip_vertically_on_load_thread(false);
		std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> image(
			stbi_load_from_memory(bytes, size, &w, &h, &channels, 0), stbi_image_free);
		stbi_set_flip_vertically_on_load_thread(true);
		std::unique_ptr<float, decltype(&stbi_image_free)> panorama(
			stbi_loadf_from_memory(bytes, size, &fw, &fh, nullptr, STBI_rgb), stbi_image_free);
		require(bool(image) == complete && bool(panorama) == complete,
				"Decode admission mismatch for " + std::string(name));
		if (complete)
			require(w > 0 && h > 0 && w == fw && h == fh && channels >= 1 && channels <= 4,
					"Decode dimensions and channels for " + std::string(name));
	};

	for (const auto& pair : imagePairs(root))
	{
		decodeCheck(pair.name, pair.shortInput, false);
		if (pair.name == "jpeg")
		{
			decodeCheck("jpeg-premature-eoi", pair.shortInput + "\xff\xd9", false); // A premature EOI cannot supply missing scan data.
			decodeCheck("jpeg-missing-eoi", std::string_view(pair.complete).substr(0, pair.complete.size() - 2), false);
		}
		decodeCheck(pair.name, pair.complete, true);
		std::cout << "Complete and truncated byte/float inputs PASS " << pair.name << '\n';
	}

	// Out-of-range palette indices must be rejected in supported BMP and TGA decoders.
	std::string badPalBmp(54, '\0');
	badPalBmp[0] = 'B';
	badPalBmp[1] = 'M';
	badPalBmp[2] = 66;
	badPalBmp[10] = 62; // 14 + 40 + 8 (2 BGRA palette entries)
	badPalBmp[14] = 40;
	badPalBmp[18] = 1;
	badPalBmp[22] = 1;
	badPalBmp[26] = 1;
	badPalBmp[28] = 8;
	badPalBmp += std::string("\0\0\xff\0\0\xff\0\0", 8); // 2 palette entries (0 and 1)
	badPalBmp += std::string("\x05\0\0\0", 4); // index 5 >= psize (2), padded to 4 bytes
	decodeCheck("bmp-bad-palette-index", badPalBmp, false);

	std::string badPalTga(18, '\0');
	badPalTga[1] = 1; // indexed
	badPalTga[2] = 1; // uncompressed paletted
	badPalTga[5] = 2; // 2 palette entries
	badPalTga[7] = 24; // 24-bit palette entries
	badPalTga[12] = 1; // width 1
	badPalTga[14] = 1; // height 1
	badPalTga[16] = 8; // 8-bit indices
	badPalTga += std::string("\0\0\xff\0\xff\0", 6); // 2 RGB palette entries
	badPalTga.push_back('\x05'); // index 5 >= 2
	decodeCheck("tga-bad-palette-index", badPalTga, false);
	const std::string badSecondHdrRow =
		"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 8\n" +
		std::string("\x02\x02\x00\x08\x88\x80\x88\x40\x88\x20\x88\x81", 12) +
		std::string("\x00\x00\x00\x00", 4);
	decodeCheck("hdr-bad-second-rle-row", badSecondHdrRow, false);
	std::cout << "Supported BMP/TGA palette and HDR row rejection PASS\n";

	for (const auto& rejected : unsupportedImages())
	{
		decodeCheck(rejected.name, rejected.bytes, false);
		std::cout << "Unsupported legacy format rejected PASS " << rejected.name << '\n';
	}
}
