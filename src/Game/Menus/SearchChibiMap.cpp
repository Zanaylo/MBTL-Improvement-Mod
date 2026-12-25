#include "Game/Menus/SearchChibiMap.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

namespace {

namespace Off = GameOffsets::SearchChibi;

constexpr int kNoSlot = -1;

uintptr_t g_rowDraw = 0;
uintptr_t g_panelDraw = 0;

uintptr_t Locate(const char* pattern, const char* label)
{
	const uintptr_t address = reinterpret_cast<uintptr_t>(BytePattern::FindOnly(ImageScanner::Code(), pattern));

	if (address == 0)
		LOG("search chibis: %s was not found, custom palettes stay off it", label);
	else
		Anchors::Record(label, address, "the owner's custom palette in the room search");

	return address;
}

}

void SearchChibiMap::Initialize()
{
	g_rowDraw = Locate(Off::kRowDraw, "Room search row");
	g_panelDraw = Locate(Off::kPanelDraw, "Room search panel");
}

uintptr_t SearchChibiMap::RowDraw()
{
	return g_rowDraw;
}

uintptr_t SearchChibiMap::PanelDraw()
{
	return g_panelDraw;
}

int SearchChibiMap::RowSlot(int room, int firstShown)
{
	const int slot = room - firstShown + 1;
	return room >= 0 && slot >= 0 && slot < kRows ? slot : kNoSlot;
}

bool SearchChibiMap::ReadRow(uintptr_t screen, int room, uintptr_t entry, int& slot, Owner& out)
{
	int32_t firstShown = 0;
	int32_t firstMember = 0;

	if (screen == 0 || entry == 0 || !TryRead(screen + Off::kFirstShown, firstShown) ||
		!TryRead(entry + Off::kEntryFirstMember, firstMember) || firstMember < 0 ||
		!TryRead(entry + Off::kEntrySteamId, out.steamId))
	{
		return false;
	}

	slot = RowSlot(room, firstShown);
	return slot != kNoSlot && ChibiHolder::Read(screen + Off::kRowChibis + slot * Off::kRowStride, out.look);
}

bool SearchChibiMap::ReadPanel(uintptr_t panel, uintptr_t look, Owner& out)
{
	return panel != 0 && look != 0 && TryRead(look - Off::kPanelSteamIdBeforeLook, out.steamId) &&
		ChibiHolder::Read(panel + Off::kPanelChibi, out.look);
}
