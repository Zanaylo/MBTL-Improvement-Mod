#include "Palette/PalettePaint.h"

#include "Palette/PaletteControl.h"
#include "Palette/PaletteOwner.h"
#include "Palette/PaletteSurface.h"
#include "Palette/PaletteTexture.h"

#include <cstring>

namespace {

struct Layer
{
	uint8_t pages[PalettePaint::kSubs][PalettePaint::kBytes];
	uint8_t mask;
};

struct Player
{
	Layer staged;
	Layer preview;
	Layer remote;

	uintptr_t owner;
	PaletteSurface::Surface own;
	PaletteSurface::Surface shared;

	unsigned revision;
};

Player g_players[PalettePaint::kSeats] = {};

bool Valid(int player, int sub)
{
	return player >= 0 && player < PalettePaint::kSeats && sub >= 0 && sub < PalettePaint::kSubs;
}

uint8_t Bit(int index)
{
	return static_cast<uint8_t>(1u << index);
}

const uint8_t* PageOf(const Layer& layer, int sub)
{
	return (layer.mask & Bit(sub)) != 0 ? layer.pages[sub] : nullptr;
}

const uint8_t* SourceFor(const Player& entry, int sub)
{
	const uint8_t* const preview = PageOf(entry.preview, sub);

	if (preview != nullptr)
		return preview;

	const uint8_t* const remote = PageOf(entry.remote, sub);
	return remote != nullptr ? remote : PageOf(entry.staged, sub);
}

PaletteSurface::Pages PagesOf(const Player& entry, bool allowed)
{
	PaletteSurface::Pages pages = {};

	for (int sub = 0; allowed && sub < PalettePaint::kSubs; ++sub)
		pages.subs[sub] = SourceFor(entry, sub);

	return pages;
}

bool SharedElsewhere(int seat, uintptr_t shared)
{
	for (int other = 0; other < PalettePaint::kSeats; ++other)
	{
		PaletteOwner::Owner owner = {};

		if (other != seat && PaletteOwner::Read(other, owner) && owner.shared == shared)
			return true;
	}

	return false;
}

void Follow(int player)
{
	Player& entry = g_players[player];
	PaletteOwner::Owner owner = {};

	if (!PaletteOwner::Read(player, owner))
	{
		entry.owner = 0;
		PaletteSurface::Forget(entry.own, nullptr);
		PaletteSurface::Forget(entry.shared, nullptr);
		return;
	}

	const PaletteSurface::Pages pages = PagesOf(entry, PaletteControl::CanWear(player));
	const bool sharedAlone = owner.shared != 0 && !SharedElsewhere(player, owner.shared);

	entry.owner = owner.address;
	PaletteSurface::Sync(entry.own, PaletteTexture::Own(owner.address), pages);
	PaletteSurface::Sync(entry.shared, sharedAlone ? PaletteTexture::Shared(owner.shared) : nullptr, pages);
}

void Put(Layer& layer, int sub, const uint8_t* colours)
{
	std::memcpy(layer.pages[sub], colours, PalettePaint::kBytes);
	layer.mask |= Bit(sub);
}

}

void PalettePaint::Stage(int player, int sub, const uint8_t* colours)
{
	if (!Valid(player, sub) || colours == nullptr)
		return;

	Put(g_players[player].staged, sub, colours);
	++g_players[player].revision;
}

void PalettePaint::Clear(int player)
{
	if (!Valid(player, 0))
		return;

	g_players[player].staged.mask = 0;
	g_players[player].preview.mask = 0;
	++g_players[player].revision;
}

bool PalettePaint::IsStaged(int player)
{
	return Valid(player, 0) && g_players[player].staged.mask != 0;
}

const uint8_t* PalettePaint::GetStaged(int player, int sub)
{
	return Valid(player, sub) ? PageOf(g_players[player].staged, sub) : nullptr;
}

void PalettePaint::Preview(int player, int sub, const uint8_t* colours)
{
	if (!Valid(player, sub) || colours == nullptr)
		return;

	g_players[player].preview.mask = 0;
	Put(g_players[player].preview, sub, colours);
}

void PalettePaint::EndPreview(int player)
{
	if (Valid(player, 0))
		g_players[player].preview.mask = 0;
}

void PalettePaint::StageRemote(int player, int sub, const uint8_t* colours)
{
	if (Valid(player, sub) && colours != nullptr)
		Put(g_players[player].remote, sub, colours);
}

void PalettePaint::ClearRemote(int player)
{
	if (Valid(player, 0))
		g_players[player].remote.mask = 0;
}

bool PalettePaint::HasRemote(int player)
{
	return Valid(player, 0) && g_players[player].remote.mask != 0;
}

const uint8_t* PalettePaint::GetRemote(int player, int sub)
{
	return Valid(player, sub) ? PageOf(g_players[player].remote, sub) : nullptr;
}

void PalettePaint::OnFrame()
{
	for (int player = 0; player < kSeats; ++player)
		Follow(player);
}

bool PalettePaint::IsPainting(int player)
{
	return Valid(player, 0) && PaletteSurface::IsPainted(g_players[player].own);
}

bool PalettePaint::ReadGameColours(int player, int sub, uint8_t* rgba)
{
	if (!Valid(player, sub) || rgba == nullptr || !g_players[player].own.known)
		return false;

	std::memcpy(rgba, g_players[player].own.rows[sub * 2].pristine, kBytes);
	return true;
}

const uint8_t* PalettePaint::GetWorn(int player, int sub)
{
	if (!Valid(player, sub) || !PaletteControl::CanWear(player))
		return nullptr;

	return SourceFor(g_players[player], sub);
}

unsigned PalettePaint::GetRevision(int player)
{
	return Valid(player, 0) ? g_players[player].revision : 0;
}
