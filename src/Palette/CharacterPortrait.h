#pragma once

#include "Core/BgraImage.h"
#include "Palette/SheetSamples.h"

#include <cstdint>
#include <vector>

namespace CharacterPortrait
{
	constexpr int kWidth = 178;
	constexpr int kHeight = 134;

	bool FromPlate(const BgraImage& plate, BgraImage& out);
	bool FromSheet(const BgraImage& sheet, const std::vector<uint8_t>& indices, const SheetSamples::Rect& card,
		BgraImage& out);
}
