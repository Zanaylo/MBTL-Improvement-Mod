#pragma once

#include "Network/RoomPaletteCodec.h"

#include <cstdint>

namespace MemberOutfits
{
	const RoomPaletteCodec::Outfit* Of(uint64_t steamId);
}
