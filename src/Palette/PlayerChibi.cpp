#include "Palette/PlayerChibi.h"

#include "Network/SteamInterfaces.h"
#include "Palette/LocalOutfit.h"
#include "Palette/MemberOutfits.h"

namespace {

constexpr int kCheckDraws = 30;

const RoomPaletteCodec::Outfit* OutfitOf(uint64_t steamId)
{
	static uint64_t self = 0;

	if (self == 0)
		self = SteamInterfaces::GetOwnSteamId();

	if (steamId != 0 && steamId == self)
		return &LocalOutfit::Current();

	return MemberOutfits::Of(steamId);
}

}

void PlayerChibi::Paint(Seat& seat, const ChibiHolder::Holder& holder, uint64_t steamId)
{
	const bool check = seat.draws++ % kCheckDraws == 0 || seat.steamId != steamId;
	seat.steamId = steamId;
	ChibiPaint::Paint(seat.chibi, holder, OutfitOf(steamId), check);
}
