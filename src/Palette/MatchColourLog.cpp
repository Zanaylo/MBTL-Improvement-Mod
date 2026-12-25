#include "Palette/MatchColourLog.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Palette/CharaLook.h"
#include "Palette/Characters.h"
#include "Palette/LookMemory.h"
#include "Palette/MatchColours.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteControl.h"
#include "Palette/PaletteOwner.h"
#include "Palette/PalettePaint.h"

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

namespace Off = GameOffsets::MatchPicks;
namespace Room = GameOffsets::RoomWatch;
namespace Palette = GameOffsets::Palette;

constexpr int kSettleFrames = 60;
constexpr int kNeverReported = -2;

int g_frames = 0;
int g_reportedSide = kNeverReported;
uint32_t g_match = 0;

using Picks = MatchColours::Pick[PaletteOwner::kSides];

static_assert(sizeof(MatchColours::Pick) == Off::kPickBytes, "the pick is read straight from the game");

uintptr_t PickAddress(int side, int32_t kind, int32_t localSide)
{
	const uintptr_t base = GetGameBaseAddress();

	if (kind == Room::kMatchKindRoom)
		return base + Room::kRoomMatchPicks + side * Room::kRoomPickStride + Room::kRoomPickChara;

	return base + (side == localSide ? Off::kLocal : Off::kRemote);
}

bool ReadPicks(Picks& picks)
{
	const uintptr_t base = GetGameBaseAddress();
	int32_t kind = 0;
	int32_t localSide = 0;

	if (ImageScanner::TimeDateStamp() != Off::kVerifiedStamp || !TryRead(base + Room::kMatchKind, kind) ||
		!TryRead(base + Room::kMatchLocalSide, localSide))
	{
		return false;
	}

	for (int side = 0; side < PaletteOwner::kSides; ++side)
	{
		if (!TryRead(PickAddress(side, kind, localSide), picks[side]))
			return false;
	}

	return true;
}

bool ReadWorn(const PaletteOwner::Owner& owner, MatchColours::Recipe& worn)
{
	uint8_t hasRecipe = 0;
	return TryRead(owner.address + Palette::kOwnerHasRecipe, hasRecipe) && hasRecipe != 0 &&
		TryRead(owner.address + Palette::kOwnerRecipe, worn);
}

std::string PartsText(const int* parts, int count)
{
	std::string text;

	for (int i = 0; i < count; ++i)
		text += (i == 0 ? "" : " ") + std::to_string(parts[i]);

	return text;
}

void WriteSide(int side, const Picks& picks, bool picksRead)
{
	PaletteOwner::Owner owner = {};

	if (!PaletteOwner::Read(PaletteOwner::SeatOf(side, 0), owner))
		return;

	MatchColours::Recipe worn = {};
	const bool wornRead = ReadWorn(owner, worn);
	const char* const verdict = picksRead && wornRead
		? MatchColours::TextOf(MatchColours::Judge(picks, side, worn))
		: "could not be compared";

	NetLog::Write("match colours: p%d %s is %s", side + 1, Characters::Name(owner.chara), verdict);

	if (picksRead)
	{
		NetLog::Write("match colours: p%d picked character %d, colour id %d, parts %s", side + 1, picks[side].chara,
			picks[side].colour, PartsText(picks[side].parts, MatchColours::kSentParts).c_str());
	}

	NetLog::Write("match colours: p%d loaded colour id %d, parts %s", side + 1, owner.colour,
		wornRead ? PartsText(worn.parts, MatchColours::kParts).c_str() : "unknown");
}

void WritePalette(int side)
{
	const int seat = PaletteOwner::SeatOf(side, 0);
	CharaLook::Look look;
	const bool remembered = LookMemory::Recall(LookMemory::Slot::Online, PaletteOwner::PickedChara(side), look);

	NetLog::Write("match colours: p%d mod palette %s, file '%s', from the opponent %s, last online EX pick here '%s'",
		side + 1, PalettePaint::IsPainting(seat) ? "painted" : "not painted", PaletteChoice::WornFile(seat),
		PalettePaint::HasRemote(seat) ? "yes" : "no", remembered ? CharaLook::ToText(look).c_str() : "none");
}

void Report(int ownSide)
{
	Picks picks = {};
	const bool picksRead = ReadPicks(picks);

	NetLog::Write("match colours: own side %s, %s, %s", ownSide == 0 ? "p1" : ownSide == 1 ? "p2" : "UNKNOWN",
		PaletteControl::IsSpectating() ? "treated as a spectator" : "treated as a player",
		NetLink::Current().custom ? "session run by an add-on" : "GGPO session");

	for (int side = 0; side < PaletteOwner::kSides; ++side)
	{
		WriteSide(side, picks, picksRead);
		WritePalette(side);
	}
}

bool IsLoaded()
{
	return PaletteControl::IsOnline() && PaletteOwner::CharaNumber(0) >= 0 && PaletteOwner::CharaNumber(1) >= 0;
}

}

void MatchColourLog::OnFrame()
{
	const uint32_t match = NetLink::Current().match;

	if (!IsLoaded() || match != g_match)
	{
		g_match = match;
		g_frames = 0;
		g_reportedSide = kNeverReported;
		return;
	}

	if (g_frames < kSettleFrames)
	{
		++g_frames;
		return;
	}

	const int ownSide = PaletteControl::LocalPlayer();

	if (ownSide == g_reportedSide)
		return;

	g_reportedSide = ownSide;

	if (NetLog::IsEnabled())
		Report(ownSide);
}
