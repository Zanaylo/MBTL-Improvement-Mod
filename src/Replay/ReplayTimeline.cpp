#include "Replay/ReplayTimeline.h"

#include <algorithm>
#include <numeric>
#include <utility>

void ReplayTimeline::SetRounds(std::vector<int> frames)
{
	m_frames = std::move(frames);
	m_total = std::accumulate(m_frames.begin(), m_frames.end(), 0);
}

int ReplayTimeline::FramesAt(int round, int played) const
{
	if (round < 0 || round >= Rounds())
		return m_total;

	return (std::min)(std::accumulate(m_frames.begin(), m_frames.begin() + round, 0) + played, m_total);
}

int ReplayTimeline::WidthAt(int frames, int width) const
{
	if (m_total <= 0)
		return 0;

	return static_cast<int>(static_cast<float>((std::min)(frames, m_total)) / static_cast<float>(m_total) * static_cast<float>(width));
}

int ReplayTimeline::MarkAfter(int round, int width) const
{
	int mark = round;

	for (int i = 0; i <= round; ++i)
		mark += WidthAt(m_frames[i], width);

	return mark;
}

void TimelineTimer::Tick(bool commanded)
{
	m_silent = 0;

	if (commanded)
		m_left = kShownFrames;
	else if (m_left > 0)
		--m_left;
}

void TimelineTimer::Present()
{
	if (m_silent <= kMostSilentPresents)
		++m_silent;
}

void TimelineTimer::Clear()
{
	m_left = 0;
}
