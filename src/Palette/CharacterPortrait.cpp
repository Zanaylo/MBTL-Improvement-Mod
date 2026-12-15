#include "Palette/CharacterPortrait.h"

#include "Core/ImageOps.h"

#include <cstring>

namespace {

constexpr int kPlateWidth = 512;
constexpr int kPlateHeight = 192;
constexpr int kFaceLeft = 306;
constexpr int kFaceTop = 13;
constexpr size_t kChannels = 4;
constexpr uint8_t kPlateBlue[kChannels] = { 150, 66, 40, 255 };

size_t PixelCount(const BgraImage& image)
{
	return static_cast<size_t>(image.width) * image.height;
}

bool Inside(const SheetSamples::Rect& area, const BgraImage& image)
{
	return area.width > 0 && area.height > 0 && area.x >= 0 && area.y >= 0 && area.x + area.width <= image.width &&
		area.y + area.height <= image.height;
}

}

bool CharacterPortrait::FromPlate(const BgraImage& plate, BgraImage& out)
{
	if (plate.width != kPlateWidth || plate.height != kPlateHeight || plate.pixels.size() < PixelCount(plate) * kChannels)
		return false;

	out = ImageOps::Crop(plate, { kFaceLeft, kFaceTop, kWidth, kHeight });
	return out.width == kWidth && out.height == kHeight;
}

bool CharacterPortrait::FromSheet(const BgraImage& sheet, const std::vector<uint8_t>& indices,
	const SheetSamples::Rect& card, BgraImage& out)
{
	const size_t count = PixelCount(sheet);

	if (!Inside(card, sheet) || indices.size() < count || sheet.pixels.size() < count * kChannels)
		return false;

	const int height = card.width * kHeight / kWidth;
	BgraImage face = ImageOps::Crop(sheet, { card.x, card.y, card.width, height });

	for (int y = 0; y < face.height; ++y)
	{
		for (int x = 0; x < face.width; ++x)
		{
			if (indices[static_cast<size_t>(card.y + y) * sheet.width + card.x + x] == 0)
				std::memcpy(&face.pixels[(static_cast<size_t>(y) * face.width + x) * kChannels], kPlateBlue, kChannels);
		}
	}

	out = ImageOps::Resized(face, kWidth, kHeight);
	return out.width == kWidth && out.height == kHeight;
}
