#pragma once

#include "Replay/ReplayTimeline.h"

namespace ReplayTimelineWatch
{
	void OnReplayKeys(bool commanded);
	void OnPresent();

	bool IsShown();
	const ReplayTimeline& Timeline();
	int FramesPlayed();
}
