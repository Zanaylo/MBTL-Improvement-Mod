#include "D3D9/GpuSyncGuard.h"

namespace {

constexpr double kFrameMs = 1000.0 / 60.0;
constexpr double kLateMarginMs = 0.5;

bool IsCostly(double waitMs, double frameMs, bool timedOut)
{
	if (timedOut)
		return true;

	const double lateMs = frameMs - kFrameMs;
	return lateMs > kLateMarginMs && waitMs >= lateMs;
}

}

void GpuSyncGuard::Reset()
{
	*this = GpuSyncGuard();
}

void GpuSyncGuard::AddFrame(double waitMs, double frameMs, bool timedOut)
{
	if (m_gaveUp)
		return;

	if (IsCostly(waitMs, frameMs, timedOut))
		++m_costly;

	m_gaveUp = m_costly >= kCostlyFramesToGiveUp;

	if (++m_frames < kWindowFrames)
		return;

	m_frames = 0;
	m_costly = 0;
}
