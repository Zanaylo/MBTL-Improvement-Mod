#pragma once

#include <cstdint>

namespace DisplaySync
{
	void OnFrame();
	void OnPresenting();
	void OnPresented();
	void Shutdown();

	bool GetTimingInfo(double& outRefreshHz, int& outRefreshesPerFrame);
	void SetPhaseOffsetNs(int64_t offsetNs);

	double ActiveBiasMs();
	const char* GetStatusText();
}
