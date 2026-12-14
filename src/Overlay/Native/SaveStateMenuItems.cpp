#include "Overlay/Native/SaveStateMenuItems.h"

#include "Game/GameOffsets.h"
#include "Game/Menus/TrainingMenu.h"
#include "Training/SaveStates/TrainingSaveStates.h"

#include <cstdint>
#include <cstdio>

namespace {

namespace MenuOff = GameOffsets::TrainingMenu;

constexpr int kSlotCount = TrainingSaveStates::kSlotCount;
constexpr int kSaveActionId = 0x1100;
constexpr int kLoadActionId = 0x1101;
constexpr int kFirstSlotId = 0x1110;
constexpr int kTotalItems = kSlotCount + 2;

const TrainingMenu::PageSpec kPage = {
	"Save States",
	"Select a slot, then Save state, Load state, or hold Up-Right + Reset in battle."
};

constexpr char kInfoSave[] = "Save the current battle state into the selected slot and return to training.";
constexpr char kInfoLoad[] = "Load the selected slot and return to training. Tip: hold Up-Right + Reset in battle.";
constexpr char kInfoSlot[] = "Confirm to select this slot for Save, Load and Up-Right + Reset.";

bool g_slotSaved[kSlotCount] = {};
char g_labels[kSlotCount][24] = {};

void FormatSlotLabel(int slot, bool saved)
{
	sprintf_s(g_labels[slot], saved ? "Slot %2d [Saved]" : "Slot %2d [Empty]", slot + 1);
}

void RefreshItems()
{
	const int selected = TrainingSaveStates::SelectedSlot();

	for (int i = 0; i < kSlotCount; ++i)
	{
		const bool saved = TrainingSaveStates::HasSlot(i);
		if (saved != g_slotSaved[i])
		{
			g_slotSaved[i] = saved;
			FormatSlotLabel(i, saved);
			TrainingMenu::SetItemWord(kFirstSlotId + i, g_labels[i]);
		}
	}

	const bool selectedHasState = selected >= 0 && selected < kSlotCount && g_slotSaved[selected];

	TrainingMenu::SetItemColour(kSaveActionId, MenuOff::kDefaultColour);
	TrainingMenu::SetItemColour(kLoadActionId, selectedHasState ? MenuOff::kDefaultColour : MenuOff::kEmptyColour);

	for (int i = 0; i < kSlotCount; ++i)
	{
		const uint32_t colour = i == selected ? MenuOff::kSelectedColour
			: (g_slotSaved[i] ? MenuOff::kDefaultColour : MenuOff::kEmptyColour);
		TrainingMenu::SetItemColour(kFirstSlotId + i, colour);
	}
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
		TrainingSaveStates::SyncMatch();

		if (!TrainingSaveStates::IsAvailable())
			return 0;

		for (int i = 0; i < kSlotCount; ++i)
		{
			g_slotSaved[i] = TrainingSaveStates::HasSlot(i);
			FormatSlotLabel(i, g_slotSaved[i]);
		}

		return kTotalItems;
	}

	TrainingMenu::ItemSpec Item(int index) const override
	{
		if (index == 0)
			return { kSaveActionId, "Save state", kInfoSave, nullptr, 0, 0, true };

		if (index == 1)
			return { kLoadActionId, "Load state", kInfoLoad, nullptr, 0, 0, true };

		const int slot = index - 2;
		if (slot < 0 || slot >= kSlotCount)
			return {};

		return { kFirstSlotId + slot, g_labels[slot], kInfoSlot, nullptr, 0, 0, true };
	}

	void BeforeUpdate() override
	{
		RefreshItems();
	}

	void AfterUpdate() override
	{
	}

	bool OnConfirm(int id) override
	{
		if (id == kSaveActionId)
		{
			TrainingSaveStates::RequestSave();
			TrainingMenu::Close();
			return true;
		}

		if (id == kLoadActionId)
		{
			TrainingSaveStates::RequestLoad();
			TrainingMenu::Close();
			return true;
		}

		const int slot = id - kFirstSlotId;
		if (slot < 0 || slot >= kSlotCount)
			return false;

		TrainingSaveStates::SelectSlot(slot);
		RefreshItems();
		return true;
	}
};

Client g_client;

}

bool SaveStateMenuItems::Install()
{
	return TrainingMenu::RegisterPage(&g_client);
}
