#pragma once

#include "Core/BgraImage.h"

#include <cstdint>

namespace ImageOps
{
	using Image = BgraImage;

	struct Rect
	{
		int x;
		int y;
		int width;
		int height;
	};

	Image Blank(int width, int height, uint32_t bgra = 0);

	Image Crop(const Image& source, const Rect& area);
	Image Resized(const Image& source, int width, int height);
}
