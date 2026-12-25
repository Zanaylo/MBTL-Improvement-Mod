#include "Overlay/Native/ReversalMenuItems.h"

#include "Game/GameOffsets.h"
#include "Game/Menus/TrainingMenu.h"
#include "Training/Dummy/ReversalDelay.h"

#include <cstdio>

namespace {

constexpr int kSlots = ReversalList::kSlots;
constexpr int kHitMoveId = GameOffsets::Reversal::kFirstMoveItemId;
constexpr int kBlockMoveId = 0x1220;
constexpr int kItemCount = kSlots * 2;

static_assert(kItemCount <= TrainingMenu::kMaxItems, "the rows do not fit the training menu");
static_assert(ReversalList::kMaxDelay == TrainingMenu::kMaxDelay, "the menu and the setup must allow the same delay");

constexpr char kInfo[] = "Action taken after blocking, and the frames the dummy waits before it.";

const TrainingMenu::PageSpec kPage = {
	"<GR_NM_ReversalAction>",
	"What the dummy does after a hit or a block, and how long it waits."
};

struct Labels
{
	char hit[kSlots][64] = {};
	char block[kSlots][64] = {};

	Labels()
	{
		for (int slot = 0; slot < kSlots; ++slot)
		{
			sprintf_s(hit[slot], "<GR_NM_ReversalAction> (On Hit) %d", slot + 1);
			sprintf_s(block[slot], "<GR_NM_ReversalAction> (On Block) %d", slot + 1);
		}
	}
};

const Labels& Texts()
{
	static const Labels labels;
	return labels;
}

bool IsSlotOf(int id, int first)
{
	return id >= first && id < first + kSlots;
}

int& DelayOf(ReversalSetup& setup, int id)
{
	return IsSlotOf(id, kHitMoveId) ? setup.hitDelays[id - kHitMoveId] : setup.block.entries[id - kBlockMoveId].delay;
}

bool& EnabledOf(ReversalSetup& setup, int id)
{
	return IsSlotOf(id, kHitMoveId) ? setup.hitEnabled[id - kHitMoveId] : setup.block.entries[id - kBlockMoveId].enabled;
}

int MoveOf(const ReversalSetup& setup, int id)
{
	const int shown = TrainingMenu::GetChoiceId(id);
	if (shown != TrainingMenu::kNoValue)
		return shown;

	return IsSlotOf(id, kHitMoveId) ? ReversalDelay::HitMove(id - kHitMoveId) : setup.block.entries[id - kBlockMoveId].move;
}

class Client : public TrainingMenu::IClient
{
public:
	TrainingMenu::PageSpec Page() const override
	{
		return kPage;
	}

	int ItemCount() const override
	{
		return ReversalDelay::IsAvailable() ? kItemCount : 0;
	}

	TrainingMenu::ItemSpec Item(int index) const override
	{
		if (index < kSlots)
		{
			TrainingMenu::ItemSpec item = { kHitMoveId + index, Texts().hit[index], nullptr, nullptr, 0, 0, false };
			item.moved = true;
			return item;
		}

		const int slot = index - kSlots;
		const int move = ReversalDelay::Current().block.entries[slot].move;
		TrainingMenu::ItemSpec item = { kBlockMoveId + slot, Texts().block[slot], kInfo, nullptr, 0, move, false };
		item.choicesOf = kHitMoveId;
		return item;
	}

	void BeforeUpdate() override
	{
		if (!ReversalDelay::IsAvailable())
			return;

		for (int slot = 0; slot < kSlots; ++slot)
			m_hitMoves[slot] = TrainingMenu::GetChoiceId(kHitMoveId + slot);

		const ReversalSetup setup = ReversalDelay::Current();
		for (int slot = 0; slot < kSlots; ++slot)
			TrainingMenu::SetChoiceId(kBlockMoveId + slot, setup.block.entries[slot].move);
	}

	void AfterUpdate() override
	{
		if (!ReversalDelay::IsAvailable())
			return;

		const ReversalSetup shown = ReversalDelay::Current();
		ReversalSetup setup = shown;

		for (int slot = 0; slot < kSlots; ++slot)
		{
			if (TrainingMenu::GetChoiceId(kHitMoveId + slot) != m_hitMoves[slot])
				setup.hitEnabled[slot] = true;

			ReversalEntry& entry = setup.block.entries[slot];
			const int move = TrainingMenu::GetChoiceId(kBlockMoveId + slot);
			if (move != TrainingMenu::kNoValue && move != entry.move)
				entry = { move, entry.delay, true };
		}

		if (setup != shown)
			ReversalDelay::Change(setup);
	}

	bool HasMarks(int id) const override
	{
		return ReversalDelay::IsAvailable() && (IsSlotOf(id, kHitMoveId) || IsSlotOf(id, kBlockMoveId));
	}

	int Delay(int id) const override
	{
		ReversalSetup setup = ReversalDelay::Current();
		return DelayOf(setup, id);
	}

	void SetDelay(int id, int frames) override
	{
		ReversalSetup setup = ReversalDelay::Current();
		DelayOf(setup, id) = frames;
		ReversalDelay::Change(setup);
	}

	bool IsChecked(int id) const override
	{
		ReversalSetup setup = ReversalDelay::Current();
		return EnabledOf(setup, id) && MoveOf(setup, id) != 0;
	}

	bool ToggleCheck(int id) override
	{
		ReversalSetup setup = ReversalDelay::Current();
		if (MoveOf(setup, id) == 0)
			return false;

		bool& enabled = EnabledOf(setup, id);
		enabled = !enabled;
		ReversalDelay::Change(setup);
		return true;
	}

private:
	int m_hitMoves[kSlots] = {};
};

Client g_client;

}

bool ReversalMenuItems::Install()
{
	return TrainingMenu::RegisterPage(&g_client);
}
