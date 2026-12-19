#pragma once

#include "Palette/PaletteTexture.h"

#include <cstdint>

struct IDirect3DTexture9;

namespace PaletteSurface
{
	constexpr int kSubs = PaletteTexture::kRows / 2;

	struct Row
	{
		uint8_t pristine[PaletteTexture::kRowBytes];
		uint8_t written[PaletteTexture::kRowBytes];
		bool ours;
	};

	struct Surface
	{
		IDirect3DTexture9* texture;
		bool known;
		bool failed;
		Row rows[PaletteTexture::kRows];
	};

	struct Pages
	{
		const uint8_t* subs[kSubs];
	};

	bool SyncRow(Row& row, const uint8_t* current, const uint8_t* source, uint8_t* wanted);

	void Forget(Surface& surface, IDirect3DTexture9* texture);
	void Sync(Surface& surface, IDirect3DTexture9* texture, const Pages& pages);

	bool IsPainted(const Surface& surface);
}
