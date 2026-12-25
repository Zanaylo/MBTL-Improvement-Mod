#include "Palette/MemberOutfits.h"

#include "Core/interfaces.h"
#include "Network/HostPalettes.h"
#include "Network/RoomPalettes.h"

namespace {

struct Entry
{
	uint64_t steamId;
	unsigned revision;
	bool found;
	RoomPaletteCodec::Outfit outfit;
};

Entry g_entries[RoomPalettes::kMaxMembers] = {};
int g_next = 0;

Entry& EntryOf(uint64_t steamId)
{
	for (Entry& entry : g_entries)
	{
		if (entry.steamId == steamId)
			return entry;
	}

	Entry& oldest = g_entries[g_next];
	g_next = (g_next + 1) % RoomPalettes::kMaxMembers;
	oldest.steamId = 0;
	return oldest;
}

}

const RoomPaletteCodec::Outfit* MemberOutfits::Of(uint64_t steamId)
{
	if (steamId == 0 || !g_settings.showOnlinePalettes)
		return nullptr;

	Entry& entry = EntryOf(steamId);
	const unsigned revision = RoomPalettes::Revision() + HostPalettes::Revision();

	if (entry.steamId != steamId || entry.revision != revision)
	{
		entry.steamId = steamId;
		entry.revision = revision;
		entry.found = RoomPalettes::Find(steamId, entry.outfit) || HostPalettes::Find(steamId, entry.outfit);
	}

	return entry.found ? &entry.outfit : nullptr;
}
