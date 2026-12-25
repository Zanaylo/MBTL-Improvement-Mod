#pragma once

class GpuSyncGuard
{
public:
	static constexpr int kWindowFrames = 60;
	static constexpr int kCostlyFramesToGiveUp = 30;

	void Reset();
	void AddFrame(double waitMs, double frameMs, bool timedOut);
	bool GaveUp() const { return m_gaveUp; }

private:
	int m_frames = 0;
	int m_costly = 0;
	bool m_gaveUp = false;
};
