#include "Game/PhaseSync.h"

#include "Game/Display/DisplaySync.h"

bool PhaseSync::GetTimingInfo(double& outRefreshHz, int& outRefreshesPerFrame)
{
	return DisplaySync::GetTimingInfo(outRefreshHz, outRefreshesPerFrame);
}

void PhaseSync::SetPhaseOffsetNs(int64_t offsetNs)
{
	DisplaySync::SetPhaseOffsetNs(offsetNs);
}

void PhaseSync::Shutdown()
{
	DisplaySync::Shutdown();
}
