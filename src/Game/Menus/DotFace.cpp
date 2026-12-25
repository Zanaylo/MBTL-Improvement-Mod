#include "Game/Menus/DotFace.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"
#include "Palette/Characters.h"

namespace {

namespace Off = GameOffsets::DotFace;

uintptr_t g_rowDraw = 0;

}

void DotFace::Initialize()
{
	g_rowDraw = reinterpret_cast<uintptr_t>(BytePattern::FindOnly(ImageScanner::Code(), Off::kRowDraw));

	if (g_rowDraw == 0)
		LOG("dot faces: the room's player list was not found, custom palettes stay off its faces");
	else
		Anchors::Record("Room list face", g_rowDraw, "custom palettes on the room's player list");
}

uintptr_t DotFace::RowDraw()
{
	return g_rowDraw;
}

bool DotFace::Read(uintptr_t face, ChibiHolder::Holder& out)
{
	out = {};
	uint8_t loaded = 0;
	ChibiHolder::Avatar& avatar = out.avatars[0];

	if (face == 0 || !TryRead(face + Off::kLoaded, loaded) || loaded == 0 ||
		!TryRead(face + Off::kPicked, out.picked) || !TryRead(face + Off::kColour, avatar.colour))
	{
		return false;
	}

	avatar.chara = Characters::MemberOf(out.picked, 0);
	avatar.paletteSlot = face + Off::kPalette;
	avatar.active = true;
	return true;
}
