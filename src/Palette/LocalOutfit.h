#pragma once

#include "Network/RoomPaletteCodec.h"

namespace LocalOutfit
{
	void RefreshShared(int picked);
	const RoomPaletteCodec::Outfit& Current();
}
