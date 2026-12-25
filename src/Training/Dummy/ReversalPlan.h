#pragma once

#include "Training/Dummy/ReversalSetup.h"

#include <cstdint>

namespace ReversalPlan
{
	enum class Trigger
	{
		Hit,
		Block
	};

	struct Pick
	{
		Trigger trigger = Trigger::Hit;
		int slot = 0;
	};

	constexpr uint32_t kIdle = 0;

	bool HasMoves(const ReversalList& list);
	int Candidates(const ReversalList& list, int (&slots)[ReversalList::kSlots]);

	uint32_t Wait(Pick pick, int delay);
	bool IsWaiting(uint32_t state);
	bool IsDue(uint32_t state);
	uint32_t Advance(uint32_t state);
	Pick PickOf(uint32_t state);
}
