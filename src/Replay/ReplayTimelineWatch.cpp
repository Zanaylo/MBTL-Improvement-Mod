#include "Replay/ReplayTimelineWatch.h"

#include "Core/logger.h"
#include "Replay/ReplayPlayback.h"
#include "Replay/ReplayStreams.h"

#include <utility>
#include <vector>

namespace {

ReplayTimeline g_timeline;
TimelineTimer g_timer;

void Measure()
{
	std::vector<int> frames;

	for (int round = 0; round < ReplayStreams::Rounds(); ++round)
		frames.push_back(ReplayStreams::FramesOf(round));

	g_timeline.SetRounds(std::move(frames));

	LOG("ReplayTimeline: %d round(s), %d frame(s), round %d at %d, seek frame %d", g_timeline.Rounds(), g_timeline.Total(),
		ReplayStreams::CurrentRound() + 1, ReplayStreams::FramesPlayed(ReplayStreams::CurrentRound()), ReplayPlayback::SeekFrame());
}

}

void ReplayTimelineWatch::OnReplayKeys(bool commanded)
{
	if (!ReplayPlayback::IsPlaying())
	{
		g_timer.Clear();
		return;
	}

	const bool wasShown = g_timer.IsShown();
	g_timer.Tick(commanded);

	if (!wasShown && g_timer.IsShown())
		Measure();
}

void ReplayTimelineWatch::OnPresent()
{
	g_timer.Present();
}

bool ReplayTimelineWatch::IsShown()
{
	return g_timer.IsShown() && g_timeline.Total() > 0 && ReplayPlayback::IsPlaying();
}

const ReplayTimeline& ReplayTimelineWatch::Timeline()
{
	return g_timeline;
}

int ReplayTimelineWatch::FramesPlayed()
{
	const int round = ReplayStreams::CurrentRound();
	return g_timeline.FramesAt(round, ReplayStreams::FramesPlayed(round));
}
