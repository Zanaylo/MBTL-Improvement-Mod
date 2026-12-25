#include "Palette/ChibiPaint.h"

#include "Core/logger.h"
#include "Palette/Characters.h"
#include "Palette/PaletteTexture.h"

namespace {

namespace Codec = RoomPaletteCodec;

bool g_logged = false;

PaletteSurface::Pages PagesFor(const Codec::Outfit* outfit, int chara)
{
	PaletteSurface::Pages pages = {};

	for (int member = 0; outfit != nullptr && member < Codec::kMembers; ++member)
	{
		if (Characters::MemberOf(outfit->picked, member) != chara)
			continue;

		for (int sub = 0; sub < PaletteSurface::kSubs; ++sub)
			pages.subs[sub] = outfit->Page(member, sub);
	}

	return pages;
}

void PaintAvatar(ChibiPaint::Painted& painted, const ChibiHolder::Avatar& avatar, const Codec::Outfit* outfit, bool check)
{
	if (!avatar.active)
		return;

	IDirect3DTexture9* const texture = PaletteTexture::InSlot(avatar.paletteSlot);
	const bool redressed = texture != painted.surface.texture || avatar.chara != painted.chara ||
		avatar.colour != painted.colour;

	if (texture == nullptr || (!redressed && !check) || (outfit == nullptr && !PaletteSurface::IsPainted(painted.surface)))
		return;

	painted.chara = avatar.chara;
	painted.colour = avatar.colour;
	PaletteSurface::Sync(painted.surface, texture, PagesFor(outfit, avatar.chara));

	if (g_logged || !PaletteSurface::IsPainted(painted.surface))
		return;

	g_logged = true;
	LOG("chibis: painted the first one, character %d", avatar.chara);
}

}

void ChibiPaint::Paint(Chibi& chibi, const ChibiHolder::Holder& holder, const Codec::Outfit* outfit, bool check)
{
	const Codec::Outfit* const worn = outfit != nullptr && outfit->picked == holder.picked ? outfit : nullptr;

	for (int i = 0; i < ChibiHolder::kAvatars; ++i)
		PaintAvatar(chibi.avatars[i], holder.avatars[i], worn, check);
}
