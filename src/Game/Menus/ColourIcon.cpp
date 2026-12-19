#include "Game/Menus/ColourIcon.h"

#include "Game/Menus/ColourSelectMap.h"
#include "Palette/Characters.h"
#include "Palette/ColorPartTable.h"
#include "Palette/IconEntryVote.h"
#include "Palette/StockPalettes.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>

namespace {

namespace Off = GameOffsets::ColourSelect;

constexpr int kRgbaStride = 4;
constexpr int kStockColours = GameOffsets::Colours::kStockSlots;

using Entries = std::array<int, Off::kSwatches>;

std::map<int, Entries> g_entries;

Entries FromParts(int chara)
{
	Entries entries;
	entries.fill(IconEntryVote::kNone);

	int found = 0;

	for (int part = 0; part < ColorPartTable::kParts && found < Off::kSwatches; ++part)
	{
		unsigned char owned[ColorPartTable::kColours] = {};

		if (ColorPartTable::Entries(chara, 0, part, owned) > 0)
			entries[found++] = owned[0];
	}

	return entries;
}

Entries Resolve(int picked)
{
	const int chara = Characters::MemberOf(picked, 0);
	const int count = StockPalettes::Load(chara) ? (std::min)(kStockColours, StockPalettes::GetCount(chara, 0)) : 0;
	Entries entries = FromParts(chara);

	const uint8_t* palettes[kStockColours] = {};
	const uint8_t* icons[kStockColours] = {};

	for (int colour = 0; colour < count; ++colour)
		palettes[colour] = StockPalettes::GetRow(chara, 0, colour);

	for (int swatch = 0; swatch < Off::kSwatches; ++swatch)
	{
		for (int colour = 0; colour < count; ++colour)
			icons[colour] = ColourSelectMap::NameSwatch(picked, colour, swatch);

		const int winner = IconEntryVote::Winner(palettes, icons, count, entries.data(), swatch);

		if (winner != IconEntryVote::kNone)
			entries[swatch] = winner;
	}

	return entries;
}

const Entries& EntriesOf(int picked)
{
	const auto known = g_entries.find(picked);
	return known != g_entries.end() ? known->second : g_entries.emplace(picked, Resolve(picked)).first->second;
}

}

ColourIcon::ColourIcon(int picked, int colour, const uint8_t* palette)
{
	if (palette == nullptr || colour < 0 || colour >= GameOffsets::Colours::kPickerSlots ||
		ColourSelectMap::NameSwatch(picked, colour, 0) == nullptr)
	{
		return;
	}

	const Entries& entries = EntriesOf(picked);

	for (int swatch = 0; swatch < kSwatches; ++swatch)
	{
		uint8_t* const target = ColourSelectMap::NameSwatch(picked, colour, swatch);

		if (target == nullptr || entries[swatch] < 0)
			continue;

		m_targets[swatch] = target;
		std::memcpy(m_saved[swatch], target, kRgb);
		std::memcpy(target, palette + entries[swatch] * kRgbaStride, kRgb);
	}
}

ColourIcon::~ColourIcon()
{
	for (int swatch = 0; swatch < kSwatches; ++swatch)
	{
		if (m_targets[swatch] != nullptr)
			std::memcpy(m_targets[swatch], m_saved[swatch], kRgb);
	}
}
