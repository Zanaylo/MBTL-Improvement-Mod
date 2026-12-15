#pragma once

#include <vector>

class ReplayTimeline
{
public:
	void SetRounds(std::vector<int> frames);

	int Rounds() const { return static_cast<int>(m_frames.size()); }
	int Total() const { return m_total; }
	int FramesAt(int round, int played) const;
	int WidthAt(int frames, int width) const;
	int MarkAfter(int round, int width) const;

private:
	std::vector<int> m_frames;
	int m_total = 0;
};

class TimelineTimer
{
public:
	static constexpr int kShownFrames = 60;
	static constexpr int kMostSilentPresents = 3;

	void Tick(bool commanded);
	void Present();
	void Clear();

	bool IsShown() const { return m_left > 0 && m_silent <= kMostSilentPresents; }

private:
	int m_left = 0;
	int m_silent = 0;
};
