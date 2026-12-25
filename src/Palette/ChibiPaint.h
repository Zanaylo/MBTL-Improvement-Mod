#pragma once

#include "Game/Menus/ChibiHolder.h"
#include "Network/RoomPaletteCodec.h"
#include "Palette/PaletteSurface.h"

namespace ChibiPaint
{
	struct Painted
	{
		PaletteSurface::Surface surface;
		int chara;
		int colour;
	};

	struct Chibi
	{
		Painted avatars[ChibiHolder::kAvatars];
	};

	void Paint(Chibi& chibi, const ChibiHolder::Holder& holder, const RoomPaletteCodec::Outfit* outfit, bool check);
}
