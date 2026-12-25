#include "Palette/MatchingChibis.h"

#include "Game/Menus/MatchingChibiMap.h"
#include "Network/MatchingLinkLog.h"
#include "Network/ModHandshake.h"
#include "Network/NetLink.h"
#include "Network/SteamInterfaces.h"
#include "Palette/ChibiOwner.h"
#include "Palette/ChibiPaint.h"
#include "Palette/LocalOutfit.h"
#include "Palette/MemberOutfits.h"

#include <windows.h>

namespace {

namespace Map = MatchingChibiMap;

constexpr int kCheckFrames = 30;

ChibiPaint::Chibi g_chibis[Map::kSides] = {};
bool g_ready = false;
bool g_open = false;
uint64_t g_self = 0;
int g_frame = 0;

const RoomPaletteCodec::Outfit* OutfitOf(int side, const Map::Screen& screen)
{
	const uint64_t steamId = screen.players[side].steamId;

	switch (ChibiOwner::Of(side, screen.localSide, steamId, g_self))
	{
	case ChibiOwner::Kind::Ourselves:
		return &LocalOutfit::Current();
	case ChibiOwner::Kind::Member:
		return MemberOutfits::Of(steamId);
	default:
		return nullptr;
	}
}

void NoteLink(const Map::Screen& screen)
{
	if (screen.localSide == Map::kNoSide)
		return;

	const uint64_t opponent = screen.players[1 - screen.localSide].steamId;
	MatchingLinkLog::Sample sample = {};
	sample.hasPeer = NetLink::HasPeer();
	sample.inLobby = NetLink::Lobby() != 0;
	sample.mod = ModHandshake::GetPeerState();
	sample.ownCardIsOurs = g_self != 0 && screen.players[screen.localSide].steamId == g_self;
	sample.opponentCardHasId = opponent != 0;
	sample.opponentPalette = MemberOutfits::Of(opponent) != nullptr;
	MatchingLinkLog::NoteOpen(sample, GetTickCount());
}

void Paint(const Map::Screen& screen, bool check)
{
	for (int side = 0; side < Map::kSides; ++side)
	{
		const ChibiHolder::Holder& look = screen.players[side].look;

		if (side == screen.localSide && check && look.avatars[0].active)
			LocalOutfit::RefreshShared(look.picked);

		ChibiPaint::Paint(g_chibis[side], look, OutfitOf(side, screen), check);
	}
}

void Close()
{
	if (!g_open)
		return;

	g_open = false;
	MatchingLinkLog::NoteClosed(GetTickCount());
}

}

void MatchingChibis::Install()
{
	g_ready = Map::Initialize();
}

void MatchingChibis::OnFrame()
{
	Map::Screen screen = {};

	if (!g_ready || !Map::Read(Map::Dialog(), Map::Info(), screen))
	{
		Close();
		return;
	}

	if (!g_open)
	{
		g_open = true;
		g_frame = 0;
	}

	if (g_self == 0)
		g_self = SteamInterfaces::GetOwnSteamId();

	NoteLink(screen);
	Paint(screen, g_frame++ % kCheckFrames == 0);
}
