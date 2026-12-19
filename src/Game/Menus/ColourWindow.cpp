#include "Game/Menus/ColourWindow.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Game/Menus/ColourIcon.h"
#include "Game/Menus/ColourPicker.h"
#include "Game/Menus/ColourPreview.h"
#include "Game/Menus/ColourSelectMap.h"
#include "Hooks/HookManager.h"
#include "Palette/ColourStep.h"

#include <cstdint>

namespace {

namespace Off = GameOffsets::ColourSelect;

using DrawWindow_t = int(__fastcall*)(uint8_t* window);
using DrawText_t = int(__thiscall*)(void* font, int unused, int x, int y, const char* text, uint32_t colour,
	uint32_t shadow, int layer);

constexpr size_t kLabelLength = 20;
constexpr unsigned char kFirstMultiByte = 0x80;
constexpr unsigned char kFirstLeadByte = 0xC0;
constexpr char kUnknownLetter = '?';

DrawWindow_t oDrawWindow = nullptr;
DrawText_t oDrawText = nullptr;

std::string g_label;
int g_textsToName = 0;

int& Field(uint8_t* window, uintptr_t offset)
{
	return *reinterpret_cast<int*>(window + offset);
}

int SideOf(const uint8_t* window)
{
	for (int side = 0; side < Off::kSides; ++side)
	{
		if (ColourSelectMap::Window(side) == reinterpret_cast<uintptr_t>(window))
			return side;
	}

	return -1;
}

int DrawExtended(uint8_t* window, int side, const ColourPicker::Shown& shown, int gameCount)
{
	int& index = Field(window, Off::kWindowIndex);
	const int gameIndex = index;
	const ColourIcon icon(shown.chara, Field(window, Off::kWindowColour), ColourPreview::Colours(side));

	index = gameCount - 1 + shown.extended;
	g_label = ColourWindow::Label(shown.extended, ColourPreview::Title(side));
	g_textsToName = Off::kNameText;

	const int result = oDrawWindow(window);

	g_textsToName = 0;
	index = gameIndex;
	return result;
}

int __fastcall HookedDrawWindow(uint8_t* window)
{
	const int side = SideOf(window);

	if (side < 0)
		return oDrawWindow(window);

	ColourPreview::Paint(side);

	ColourPicker::Shown shown = {};

	if (!ColourPicker::Describe(side, shown) || shown.chara != Field(window, Off::kWindowChara))
		return oDrawWindow(window);

	int& count = Field(window, Off::kWindowCount);
	const int gameCount = count;
	count = gameCount + shown.count;

	const int result = shown.extended == ColourStep::kNoExtended
		? oDrawWindow(window)
		: DrawExtended(window, side, shown, gameCount);

	count = gameCount;
	return result;
}

int __fastcall HookedDrawText(void* font, void*, int unused, int x, int y, const char* text, uint32_t colour,
	uint32_t shadow, int layer)
{
	if (g_textsToName > 0 && --g_textsToName == 0)
		text = g_label.c_str();

	return oDrawText(font, unused, x, y, text, colour, shadow, layer);
}

}

std::string ColourWindow::Label(int extended, const char* title)
{
	std::string label = Formatted("EX%02d ", extended);

	for (const char* letter = title; *letter != '\0' && label.size() < kLabelLength; ++letter)
	{
		const auto byte = static_cast<unsigned char>(*letter);

		if (byte < kFirstMultiByte)
			label.push_back(*letter);

		if (byte >= kFirstLeadByte)
			label.push_back(kUnknownLetter);
	}

	return label;
}

bool ColourWindow::Install()
{
	const ColourSelectMap::Addresses& addresses = ColourSelectMap::Get();

	return HookManager::CreateHook(addresses.text, reinterpret_cast<void*>(&HookedDrawText),
			reinterpret_cast<void**>(&oDrawText), "colour picker text") &&
		HookManager::CreateHook(addresses.window, reinterpret_cast<void*>(&HookedDrawWindow),
			reinterpret_cast<void**>(&oDrawWindow), "colour picker window");
}
