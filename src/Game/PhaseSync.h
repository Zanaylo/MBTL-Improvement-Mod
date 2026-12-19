#pragma once

#include <cstdint>

namespace PhaseSync
{
	bool GetTimingInfo(double& outRefreshHz, int& outRefreshesPerFrame);
	void SetPhaseOffsetNs(int64_t offsetNs);
	void Shutdown();
}
