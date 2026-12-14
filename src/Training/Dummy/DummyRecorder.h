#pragma once

#include <cstdint>

namespace DummyRecorder
{
	bool Install();
	bool IsInstalled();

	void Update();

	int GetLeadInRemaining();
	int GetLeadInLength();
	uint64_t GetRestartCount();
}
