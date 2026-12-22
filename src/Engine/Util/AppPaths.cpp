#include "pch.hpp"
#include "AppPaths.hpp"

#include <Windows.h>
#include <ShlObj.h>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>

namespace
{
	std::filesystem::path executableDirectory()
	{
		std::wstring path(MAX_PATH, L'\0');
		for (;;)
		{
			const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
			if (length == 0)
				throw std::system_error(GetLastError(), std::system_category(), "GetModuleFileNameW");
			if (length < path.size())
			{
				path.resize(length);
				return std::filesystem::path(path).parent_path();
			}
			path.resize(path.size() * 2);
		}
	}

	std::filesystem::path directoryOverride(const wchar_t* variable, const char* name)
	{
		const wchar_t* value = _wgetenv(variable);
		if (!value || !*value)
			return {};
		std::filesystem::path directory(value);
		if (!directory.is_absolute())
			throw std::invalid_argument(std::string(name) + " must name an absolute directory");
		return directory.lexically_normal();
	}

	std::filesystem::path stateDirectory()
	{
		auto state = directoryOverride(L"CAMENGINE_STATE_DIR", "CAMENGINE_STATE_DIR");
		if (!state.empty())
			return state;

		wchar_t* path = nullptr;
		const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DONT_VERIFY, nullptr, &path);
		const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> localAppData(path, &CoTaskMemFree);
		if (FAILED(result))
		{
			std::fprintf(stderr, "CamEngine: could not locate Local AppData for writable state (0x%08lX)\n",
						 static_cast<unsigned long>(result));
			return {};
		}
		return std::filesystem::path(localAppData.get()) / "CamEngine";
	}

	AppPaths resolvePaths()
	{
		const auto directory = executableDirectory();
		auto shaders = directoryOverride(L"CAMENGINE_SHADER_DIR", "CAMENGINE_SHADER_DIR");
		if (shaders.empty())
			shaders = directory / "Shaders";
		auto environmentMaps = directoryOverride(L"CAMENGINE_ENVIRONMENT_DIR", "CAMENGINE_ENVIRONMENT_DIR");
		if (environmentMaps.empty())
			environmentMaps = directory / "assets" / "environments";
		return {directory / "assets", environmentMaps, shaders, directory / "imgui-default.ini", stateDirectory()};
	}
}

const AppPaths& appPaths()
{
	static const AppPaths paths = resolvePaths();
	return paths;
}
