#include "Palette/PaletteSurface.h"

#include "Core/logger.h"

#include <cstring>

namespace {

constexpr int kEntryBytes = 4;
constexpr int kRgbBytes = 3;

void Blend(const uint8_t* source, const uint8_t* pristine, uint8_t* target)
{
	std::memcpy(target, pristine, PaletteTexture::kRowBytes);

	for (int at = kEntryBytes; at < PaletteTexture::kRowBytes; at += kEntryBytes)
		std::memcpy(target + at, source + at, kRgbBytes);
}

}

bool PaletteSurface::SyncRow(Row& row, const uint8_t* current, const uint8_t* source, uint8_t* wanted)
{
	const bool stillOurs = row.ours && std::memcmp(current, row.written, PaletteTexture::kRowBytes) == 0;

	if (!stillOurs)
		std::memcpy(row.pristine, current, PaletteTexture::kRowBytes);

	row.ours = source != nullptr;

	if (source == nullptr)
	{
		std::memcpy(wanted, row.pristine, PaletteTexture::kRowBytes);
		return std::memcmp(wanted, current, PaletteTexture::kRowBytes) != 0;
	}

	Blend(source, row.pristine, wanted);
	std::memcpy(row.written, wanted, PaletteTexture::kRowBytes);
	return std::memcmp(wanted, current, PaletteTexture::kRowBytes) != 0;
}

void PaletteSurface::Forget(Surface& surface, IDirect3DTexture9* texture)
{
	std::memset(&surface, 0, sizeof(surface));
	surface.texture = texture;
}

void PaletteSurface::Sync(Surface& surface, IDirect3DTexture9* texture, const Pages& pages)
{
	if (texture != surface.texture)
		Forget(surface, texture);

	if (texture == nullptr)
		return;

	static uint8_t current[PaletteTexture::kBytes];
	static uint8_t wanted[PaletteTexture::kBytes];

	if (!PaletteTexture::Read(texture, current))
	{
		if (!surface.failed)
			LOG("palette paint: the palette texture at 0x%p could not be read", texture);

		surface.failed = true;
		return;
	}

	uint32_t changed = 0;

	for (int row = 0; row < PaletteTexture::kRows; ++row)
	{
		const size_t at = static_cast<size_t>(row) * PaletteTexture::kRowBytes;

		if (SyncRow(surface.rows[row], current + at, pages.subs[row / 2], wanted + at))
			changed |= 1u << row;
	}

	surface.known = true;

	if (changed != 0)
		PaletteTexture::Write(texture, wanted, changed);
}

bool PaletteSurface::IsPainted(const Surface& surface)
{
	for (const Row& row : surface.rows)
	{
		if (row.ours)
			return true;
	}

	return false;
}
