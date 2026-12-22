#pragma once

#include <cmath>
#include <vector>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

inline void require(bool condition, std::string_view message)
{
	if (!condition)
		throw std::runtime_error(std::string(message));
}

inline bool nearlyEqual(float actual, float expected, float tolerance = 1e-4f)
{
	return std::abs(actual - expected) <= tolerance;
}

inline void expectBaselineFailure(std::string_view issue, bool reproduced, std::string_view observation)
{
	std::cout << issue << (reproduced ? " XFAIL " : " unexpected baseline result: ") << observation << '\n';
	require(reproduced, "Review the issue fixture and replace its expected failure when the owning fix lands");
}

void verifyGraphics(const std::filesystem::path& source, const std::filesystem::path& model);
void verifyStartup();
void verifyAdmission(const std::filesystem::path& shaders, const std::filesystem::path& model);

struct ImagePair
{
	std::string name;
	std::string complete;
	std::string shortInput;
};

struct RejectedImage
{
	std::string name;
	std::string bytes;
};

std::vector<ImagePair> imagePairs(const std::filesystem::path& root);
std::vector<RejectedImage> unsupportedImages();
void verifyImageInputs(const std::filesystem::path& root);
