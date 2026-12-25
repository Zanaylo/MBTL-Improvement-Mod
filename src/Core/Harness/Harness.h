#pragma once

namespace Harness
{
	constexpr const char* kEnvironmentVariable = "MBTL_IM_HARNESS";
	constexpr const char* kPipeName = "\\\\.\\pipe\\mbtl-im-harness";

	bool IsActive();

	void InstallEarly();
	void Start();
}
