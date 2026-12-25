#include "Training/Dummy/ReversalPlan.h"

#include <algorithm>

namespace {

constexpr uint32_t kMark = 0x52440000u;
constexpr uint32_t kMarkMask = 0xFFFF0000u;
constexpr uint32_t kBlockBit = 0x8000u;
constexpr uint32_t kSlotShift = 8;
constexpr uint32_t kSlotMask = 0x7u;
constexpr uint32_t kStepsMask = 0xFFu;
constexpr uint32_t kDueSteps = 1;

uint32_t StepsLeft(uint32_t state)
{
	return state & kStepsMask;
}

}

bool ReversalPlan::HasMoves(const ReversalList& list)
{
	return std::any_of(std::begin(list.entries), std::end(list.entries),
		[](const ReversalEntry& entry) { return entry.move != 0; });
}

int ReversalPlan::Candidates(const ReversalList& list, int (&slots)[ReversalList::kSlots])
{
	int count = 0;

	for (int slot = 0; slot < ReversalList::kSlots; ++slot)
	{
		if (list.entries[slot].IsActive())
			slots[count++] = slot;
	}

	return count;
}

uint32_t ReversalPlan::Wait(Pick pick, int delay)
{
	const uint32_t trigger = pick.trigger == Trigger::Block ? kBlockBit : 0;
	return kMark | trigger | (static_cast<uint32_t>(pick.slot) << kSlotShift) |
		(static_cast<uint32_t>(delay) + kDueSteps);
}

bool ReversalPlan::IsWaiting(uint32_t state)
{
	return (state & kMarkMask) == kMark;
}

bool ReversalPlan::IsDue(uint32_t state)
{
	return IsWaiting(state) && StepsLeft(state) == kDueSteps;
}

uint32_t ReversalPlan::Advance(uint32_t state)
{
	if (!IsWaiting(state))
		return state;

	return StepsLeft(state) <= kDueSteps ? kIdle : state - 1;
}

ReversalPlan::Pick ReversalPlan::PickOf(uint32_t state)
{
	return {
		(state & kBlockBit) != 0 ? Trigger::Block : Trigger::Hit,
		static_cast<int>((state >> kSlotShift) & kSlotMask)
	};
}
