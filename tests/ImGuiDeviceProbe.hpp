#pragma once

namespace startup_fixture
{
	enum class ImGuiDeviceFailure { None, Compile, Link, FontUpload };
	void installImGuiDeviceProbe(ImGuiDeviceFailure failure);
	void verifyImGuiDeviceProbe(ImGuiDeviceFailure failure);
}
