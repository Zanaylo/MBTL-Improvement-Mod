#include "Game/Menus/ColourPreview.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Game/Menus/ColourPicker.h"
#include "Game/Menus/ColourSelectMap.h"
#include "Palette/Characters.h"
#include "Palette/PaletteFile.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PaletteSurface.h"
#include "Palette/PaletteTexture.h"

#include <cstring>
#include <memory>

namespace {

namespace Off = GameOffsets::ColourSelect;
namespace Palette = GameOffsets::Palette;

constexpr int kEntryBytes = 4;
constexpr int kRgbBytes = 3;
constexpr uint8_t kEffectSet = 255;

struct Member
{
	std::unique_ptr<PaletteFile::Content> content;
	uint8_t effects[PaletteFile::kBytes];
	PaletteSurface::Surface surface;
	PaletteSurface::Row effectRow;
};

struct Side
{
	int chara = -1;
	CharaLook::Look look;
	Member members[CharaLook::kMembers] = {};
};

Side g_sides[Off::kSides];

void ReadMember(Member& member, int chara, const std::string& file)
{
	member.content.reset();

	if (chara < 0 || file.empty())
		return;

	std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (!PaletteFile::Load(PaletteLibrary::PathOf(chara, file.c_str()), *content))
		return;

	std::memcpy(member.effects, content->pages[0], sizeof(member.effects));

	for (int at = kEntryBytes; content->hasEffects && at < PaletteFile::kBytes; at += kEntryBytes)
	{
		if (content->effects[at + kRgbBytes] == kEffectSet)
			std::memcpy(member.effects + at, content->effects + at, kRgbBytes);
	}

	member.content = std::move(content);
}

void Show(Side& side, int chara, const CharaLook::Look& look)
{
	if (side.chara == chara && CharaLook::Same(side.look, look))
		return;

	side.chara = chara;
	side.look = look;

	for (int i = 0; i < CharaLook::kMembers; ++i)
		ReadMember(side.members[i], Characters::MemberOf(chara, i), look.files[i]);
}

void PaintEffects(Member& member, uintptr_t owner)
{
	const uintptr_t buffer = owner + Palette::kOwnerEffectColours;
	uint8_t current[PaletteTexture::kRowBytes] = {};
	uint8_t wanted[PaletteTexture::kRowBytes] = {};

	if (!TryRead(buffer, current))
		return;

	if (PaletteSurface::SyncRow(member.effectRow, current, member.content != nullptr ? member.effects : nullptr, wanted))
		TryWrite(buffer, wanted);
}

void PaintMember(Member& member, int chara, uintptr_t owner)
{
	int shown = -1;

	if (owner == 0 || !TryRead(owner + Palette::kOwnerChara, shown) || shown != chara)
	{
		PaletteSurface::Forget(member.surface, nullptr);
		member.effectRow.ours = false;
		return;
	}

	if (member.content == nullptr && !PaletteSurface::IsPainted(member.surface))
		return;

	PaletteSurface::Pages pages = {};

	for (int sub = 0; member.content != nullptr && sub < PaletteFile::kSubPalettes; ++sub)
	{
		if ((member.content->subMask & (1u << sub)) != 0)
			pages.subs[sub] = member.content->pages[sub];
	}

	PaletteSurface::Sync(member.surface, PaletteTexture::Own(owner), pages);
	PaintEffects(member, owner);
}

}

void ColourPreview::Paint(int side)
{
	ColourPicker::Shown shown = {};
	const bool extended = ColourPicker::Describe(side, shown) && shown.look != nullptr;
	const int chara = *ColourSelectMap::Chara(side);

	Show(g_sides[side], chara, extended ? *shown.look : CharaLook::Look());

	for (int i = 0; i < CharaLook::kMembers; ++i)
	{
		const int member = Characters::MemberOf(chara, i);

		if (member >= 0)
			PaintMember(g_sides[side].members[i], member, ColourSelectMap::PreviewOwner(side, i));
	}
}

const uint8_t* ColourPreview::Colours(int side)
{
	const Member& main = g_sides[side].members[0];
	return main.content != nullptr ? main.content->pages[0] : nullptr;
}

const char* ColourPreview::Title(int side)
{
	for (const Member& member : g_sides[side].members)
	{
		if (member.content != nullptr)
			return member.content->info.name;
	}

	return "";
}
