#include "Overlay/Native/SaveStateMenuItems.h"

#include "Game/GameOffsets.h"
#include "Game/Menus/TrainingMenu.h"
#include "Overlay/Native/SaveStateLabels.h"
#include "Training/SaveStates/TrainingSaveStates.h"

#include <cstdint>
#include <cstring>

namespace {

namespace MenuOff = GameOffsets::TrainingMenu;

constexpr int kSlotCount = TrainingSaveStates::kSlotCount;
constexpr int kSaveActionId = 0x1100;
constexpr int kLoadActionId = 0x1101;
constexpr int kFirstSlotId = 0x1110;
constexpr int kTotalItems = kSlotCount + 2;

const TrainingMenu::PageSpec kPage = {
	"Save States",
	"Select a slot, then Save state, Load state, or press Reset in battle while holding the load direction."
};

constexpr char kInfoSave[] = "Save the current battle state into the selected slot and return to training.";
constexpr char kInfoLoad[] = "Load the selected slot and return to training. In battle, hold the load direction (Up-Right by default) and press Reset.";
constexpr char kInfoSlot[] = "Confirm to select this slot for Save, Load and the Reset shortcut.";

using Label = char[SaveStateLabels::kBytes];

bool g_slotSaved[kSlotCount] = {};
Label g_labels[kSlotCount] = {};
Label g_saveLabel = {};
Label g_loadLabel = {};

void FormatLabels(int selected)
{
	SaveStateLabels::Action("Save state", selected, g_saveLabel, sizeof(g_saveLabel));
	SaveStateLabels::Action("Load state", selected, g_loadLabel, sizeof(g_loadLabel));

	for (int i = 0; i < kSlotCount; ++i)
	{
		g_slotSaved[i] = TrainingSaveStates::HasSlot(i);
		SaveStateLabels::Slot(i, g_slotSaved[i], i == selected, g_labels[i], sizeof(g_labels[i]));
	}
}

void RefreshWord(int id, const Label& before, const Label& now)
{
	if (std::strcmp(before, now) != 0)
		TrainingMenu::SetItemWord(id, now);
}

void RefreshLabels(int selected)
{
	Label labels[kSlotCount];
	Label save;
	Label load;
	std::memcpy(labels, g_labels, sizeof(labels));
	std::memcpy(save, g_saveLabel, sizeof(save));
	std::memcpy(load, g_loadLabel, sizeof(load));

	FormatLabels(selected);
	RefreshWord(kSaveActionId, save, g_saveLabel);
	RefreshWord(kLoadActionId, load, g_loadLabel);

	for (int i = 0; i < kSlotCount; ++i)
		RefreshWord(kFirstSlotId + i, labels[i], g_labels[i]);
}

void RefreshItems()
{
	const int selected = TrainingSaveStates::SelectedSlot();

	RefreshLabels(selected);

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

		FormatLabels(TrainingSaveStates::SelectedSlot());

		return kTotalItems;
	}

	TrainingMenu::ItemSpec Item(int index) const override
	{
		if (index == 0)
			return { kSaveActionId, g_saveLabel, kInfoSave, nullptr, 0, 0, true };

		if (index == 1)
			return { kLoadActionId, g_loadLabel, kInfoLoad, nullptr, 0, 0, true };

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
