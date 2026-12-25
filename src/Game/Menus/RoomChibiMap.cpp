#include "Game/Menus/RoomChibiMap.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

namespace {

namespace Off = GameOffsets::RoomChibi;

uintptr_t g_entries = 0;
uintptr_t g_members = 0;

}

bool RoomChibiMap::Initialize()
{
	const uint8_t* const site = BytePattern::FindOnly(ImageScanner::Code(), Off::kLoop);

	if (site == nullptr)
	{
		LOG("room chibis: the room's chibi loop was not found, custom palettes stay off them");
		return false;
	}

	g_entries = ImageScanner::ReadDword(site + Off::kLoopEntriesAt);
	g_members = ImageScanner::ReadDword(site + Off::kLoopMembersAt);
	Anchors::Record("Room chibis", g_entries, "custom palettes in rooms");
	return true;
}

uintptr_t RoomChibiMap::Entries()
{
	return g_entries;
}

uintptr_t RoomChibiMap::Members()
{
	return g_members;
}

int RoomChibiMap::LocalSlot()
{
	uint16_t slot = 0;
	return g_members != 0 && TryRead(g_members - Off::kLocalSlotBefore, slot) && slot < kSlots ? slot : -1;
}

bool RoomChibiMap::Read(int slot, Chibi& out)
{
	out = {};

	if (g_entries == 0 || slot < 0 || slot >= kSlots)
		return false;

	const uintptr_t entry = g_entries + slot * Off::kEntryStride;
	const uintptr_t member = g_members + slot * GameOffsets::RoomWatch::kRoomMemberStride;
	uint8_t active = 0;
	int32_t link = Off::kNoMember;

	if (!TryRead(entry + Off::kEntryActive, active) || active == 0 ||
		!TryRead(member, link) || link == Off::kNoMember ||
		!TryRead(member + Off::kMemberSteamId, out.steamId))
	{
		return false;
	}

	return ChibiHolder::Read(entry + Off::kEntryHolder, out.look);
}
