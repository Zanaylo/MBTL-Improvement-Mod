#include "Game/Menus/ColourPicker.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Game/Menus/ColourSelectMap.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Palette/Characters.h"
#include "Palette/ColourStep.h"
#include "Palette/ExtendedLooks.h"
#include "Palette/LookMemory.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteControl.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace {

namespace Off = GameOffsets::ColourSelect;
namespace Scenes = GameOffsets::MainMenu;

struct PickerInput
{
	uint8_t head[4];
	uint8_t lever;
	uint8_t pad[3];
	uint32_t buttons;
};

using PickerInput_t = int(__fastcall*)(int side, PickerInput* input);
using PickerList_t = int(__fastcall*)(int side, int* colours);

constexpr int kNobody = -1;
constexpr int kUnparked = -1;
constexpr int kStepRight = 1;
constexpr int kStepLeft = -1;

struct Choice
{
	int chara = kNobody;
	bool open = false;
	int extended = ColourStep::kNoExtended;
	int parked = kUnparked;
	std::vector<CharaLook::Look> looks;
};

PickerInput_t oPickerInput = nullptr;
Choice g_choices[Off::kSides];

bool IsSide(int side)
{
	return side >= 0 && side < Off::kSides;
}

bool Eligible(int side)
{
	const bool sideUnknown = PaletteControl::IsOnline() && PaletteControl::LocalPlayer() < 0;
	return g_settings.paletteExtendedSlots && !sideUnknown && PaletteControl::CanEdit(side);
}

LookMemory::Slot SlotOf(int side)
{
	const bool network = PaletteControl::IsOnline() || SceneWatch::LastHub() == Scenes::kSceneNetwork;
	return LookMemory::SlotOf(side, network);
}

int CountOf(const Choice& choice)
{
	return static_cast<int>(choice.looks.size());
}

void Load(int side)
{
	Choice& choice = g_choices[side];
	choice = Choice();
	choice.chara = *ColourSelectMap::Chara(side);

	if (Characters::MemberOf(choice.chara, 0) < 0)
		return;

	choice.looks = ExtendedLooks::List(choice.chara);

	const CharaLook::Look last = PaletteChoice::LastLook(SlotOf(side), choice.chara);
	choice.extended = ExtendedLooks::SlotOf(choice.looks, last);

	if (choice.extended != ColourStep::kNoExtended || CharaLook::IsStock(last) ||
		!ExtendedLooks::Exists(choice.chara, last))
	{
		return;
	}

	choice.looks.push_back(last);
	choice.extended = CountOf(choice);
}

Choice& Follow(int side)
{
	Choice& choice = g_choices[side];

	if (choice.chara != *ColourSelectMap::Chara(side))
		Load(side);

	if (choice.parked != kUnparked && choice.parked != *ColourSelectMap::Colour(side))
	{
		choice.extended = ColourStep::kNoExtended;
		choice.parked = kUnparked;
	}

	return choice;
}

int DeltaOf(int side, const PickerInput& input)
{
	const int* const secondRow = ColourSelectMap::SecondRow(side);

	if (secondRow == nullptr || *secondRow != 0)
		return 0;

	if (input.lever == Off::kLeverRight)
		return kStepRight;

	return input.lever == Off::kLeverLeft ? kStepLeft : 0;
}

int LandOn(int side, PickerInput* input, const int* colours, int count, int target, int delta)
{
	int* const secondRow = ColourSelectMap::SecondRow(side);

	if (secondRow == nullptr)
		return oPickerInput(side, input);

	const uint8_t lever = input->lever;
	const int row = *secondRow;

	*ColourSelectMap::Colour(side) = colours[ColourStep::LeadIn(count, target, delta)];
	input->lever = delta < 0 ? Off::kLeverLeft : Off::kLeverRight;
	*secondRow = 0;

	const int result = oPickerInput(side, input);

	input->lever = lever;
	*secondRow = row;

	if (g_choices[side].extended != ColourStep::kNoExtended)
		g_choices[side].parked = *ColourSelectMap::Colour(side);

	return result;
}

int ReadList(int side, int* colours)
{
	return reinterpret_cast<PickerList_t>(ColourSelectMap::Get().list)(side, colours);
}

int Open(int side, PickerInput* input)
{
	Load(side);
	g_choices[side].open = true;

	int colours[Off::kListCapacity] = {};
	const int count = ReadList(side, colours);

	if (g_choices[side].extended == ColourStep::kNoExtended || count <= 0)
		return oPickerInput(side, input);

	return LandOn(side, input, colours, count, ColourStep::kParkIndex, kStepRight);
}

int Route(int side, PickerInput* input)
{
	Choice& choice = Follow(side);

	if (!choice.open)
		return Open(side, input);

	const int delta = DeltaOf(side, *input);

	if (delta == 0 || choice.looks.empty())
		return oPickerInput(side, input);

	int colours[Off::kListCapacity] = {};
	const int count = ReadList(side, colours);
	const int* const found = std::find(colours, colours + count, *ColourSelectMap::Colour(side));
	const int current = found != colours + count ? static_cast<int>(found - colours) : 0;

	const ColourStep::Result move =
		ColourStep::Step(count, { current, choice.extended }, CountOf(choice), delta);

	choice.extended = move.extended;
	choice.parked = kUnparked;

	if (move.gameHandles)
		return oPickerInput(side, input);

	return LandOn(side, input, colours, count, move.listIndex, delta);
}

void Confirm(int side)
{
	Choice& choice = g_choices[side];
	choice.open = false;

	if (Characters::MemberOf(choice.chara, 0) < 0)
		return;

	const bool extended = choice.extended != ColourStep::kNoExtended;
	choice.parked = extended ? *ColourSelectMap::Colour(side) : kUnparked;

	const CharaLook::Look look = extended ? choice.looks[choice.extended - 1] : CharaLook::Look();
	LookMemory::Confirm(SlotOf(side), choice.chara, look);

	LOG("colour picker: p%d took %s for %s, '%s'", side + 1, extended ? "an EX colour" : "a game colour",
		Characters::Name(choice.chara), CharaLook::ToText(look).c_str());
}

int __fastcall HookedPickerInput(int side, PickerInput* input)
{
	if (input == nullptr || !IsSide(side) || !Eligible(side))
		return oPickerInput(side, input);

	const int result = Route(side, input);

	if (result == Off::kConfirmed)
		Confirm(side);

	if (result == Off::kCancelled)
		Load(side);

	return result;
}

}

bool ColourPicker::Install()
{
	return HookManager::CreateHook(ColourSelectMap::Get().input, reinterpret_cast<void*>(&HookedPickerInput),
		reinterpret_cast<void**>(&oPickerInput), "colour picker");
}

// When the selection timer runs out the match starts without a confirm from the picker.
void ColourPicker::OnFrame()
{
	const uint32_t scene = SceneWatch::Current();

	if (scene == Scenes::kSceneCharaSelect)
		return;

	for (int side = 0; side < Off::kSides; ++side)
	{
		if (g_choices[side].chara == kNobody)
			continue;

		if (g_choices[side].open && scene == Scenes::kScenePreBattle)
			Confirm(side);

		g_choices[side] = Choice();
	}
}

bool ColourPicker::Describe(int side, Shown& out)
{
	if (!IsSide(side) || oPickerInput == nullptr || !Eligible(side))
		return false;

	const Choice& choice = Follow(side);

	if (choice.looks.empty())
		return false;

	out.chara = choice.chara;
	out.extended = choice.extended;
	out.count = CountOf(choice);
	out.look = choice.extended != ColourStep::kNoExtended ? &choice.looks[choice.extended - 1] : nullptr;
	return true;
}
