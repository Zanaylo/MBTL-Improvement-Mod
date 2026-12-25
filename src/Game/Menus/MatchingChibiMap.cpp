#include "Game/Menus/MatchingChibiMap.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

namespace {

namespace Off = GameOffsets::MatchingChibi;

uintptr_t g_dialog = 0;
uintptr_t g_info = 0;

bool IsShown(uintptr_t dialog)
{
	int32_t state = 0;
	return dialog != 0 && TryRead(dialog, state) && state >= Off::kFirstShownState && state <= Off::kLastShownState;
}

}

bool MatchingChibiMap::Initialize()
{
	const uint8_t* const site = BytePattern::FindOnly(ImageScanner::Code(), Off::kDraw);

	if (site == nullptr)
	{
		LOG("matching chibis: the opponent found screen was not found, custom palettes stay off it");
		return false;
	}

	g_dialog = ImageScanner::ReadDword(site + Off::kDrawDialogAt);
	g_info = ImageScanner::ReadDword(site + Off::kDrawInfoAt);
	Anchors::Record("Matching chibis", g_dialog, "custom palettes when an opponent is found");
	return true;
}

uintptr_t MatchingChibiMap::Dialog()
{
	return g_dialog;
}

uintptr_t MatchingChibiMap::Info()
{
	return g_info;
}

bool MatchingChibiMap::Read(uintptr_t dialog, uintptr_t info, Screen& out)
{
	out = {};
	out.localSide = kNoSide;
	int32_t localSide = kNoSide;

	if (info == 0 || !IsShown(dialog) || !TryRead(info + Off::kLocalSide, localSide))
		return false;

	if (localSide >= 0 && localSide < kSides)
		out.localSide = localSide;

	for (int side = 0; side < kSides; ++side)
	{
		Player& player = out.players[side];

		if (!ChibiHolder::Read(dialog + Off::kChibis + side * Off::kChibiStride, player.look) ||
			!TryRead(dialog + Off::kCardSteamId + side * Off::kCardStride, player.steamId))
		{
			return false;
		}
	}

	return true;
}
