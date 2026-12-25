#include "Palette/RoomChibis.h"

#include "Game/GameOffsets.h"
#include "Game/Menus/RoomChibiMap.h"
#include "Game/SceneWatch.h"
#include "Network/HostPalettes.h"
#include "Network/NetLink.h"
#include "Network/SteamInterfaces.h"
#include "Palette/ChibiOwner.h"
#include "Palette/ChibiPaint.h"
#include "Palette/LocalOutfit.h"
#include "Palette/MemberOutfits.h"

namespace {

namespace Codec = RoomPaletteCodec;

constexpr int kCheckFrames = 30;

ChibiPaint::Chibi g_chibis[RoomChibiMap::kSlots] = {};
bool g_ready = false;
bool g_showsUs = false;
uint64_t g_self = 0;
int g_frame = 0;

const Codec::Outfit* WishOf(int slot, const RoomChibiMap::Chibi& chibi, bool check)
{
	switch (ChibiOwner::Of(slot, RoomChibiMap::LocalSlot(), chibi.steamId, g_self))
	{
	case ChibiOwner::Kind::Ourselves:
		g_showsUs = true;

		if (check)
			LocalOutfit::RefreshShared(chibi.look.picked);

		return &LocalOutfit::Current();
	case ChibiOwner::Kind::Member:
		return MemberOutfits::Of(chibi.steamId);
	default:
		return nullptr;
	}
}

}

void RoomChibis::Install()
{
	g_ready = RoomChibiMap::Initialize();
}

void RoomChibis::OnFrame()
{
	g_showsUs = false;

	if (!g_ready || NetLink::Lobby() == 0 || SceneWatch::Current() != GameOffsets::MainMenu::kSceneNetwork)
		return;

	const bool check = ++g_frame % kCheckFrames == 0;

	if (g_self == 0 && check)
		g_self = SteamInterfaces::GetOwnSteamId();

	for (int slot = 0; slot < RoomChibiMap::kSlots; ++slot)
	{
		RoomChibiMap::Chibi chibi = {};

		if (!RoomChibiMap::Read(slot, chibi))
			continue;

		ChibiPaint::Paint(g_chibis[slot], chibi.look, WishOf(slot, chibi, check), check);
	}

	if (g_showsUs)
		HostPalettes::NoteRoom(NetLink::Lobby());
}

bool RoomChibis::ShowsUs()
{
	return g_showsUs;
}
