#pragma once

#include <cstdint>

namespace ReplayStreams
{
	struct Range
	{
		uintptr_t first = 0;
		int count = 0;
	};

	int Rounds();
	int CurrentRound();

	Range Of(uint32_t round);
	int FramesOf(uint32_t round);
	int FramesPlayed(uint32_t round);
}
