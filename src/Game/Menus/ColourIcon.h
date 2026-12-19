#pragma once

#include "Game/GameOffsets.h"

#include <cstdint>

class ColourIcon
{
public:
	ColourIcon(int picked, int colour, const uint8_t* palette);
	~ColourIcon();

	ColourIcon(const ColourIcon&) = delete;
	ColourIcon& operator=(const ColourIcon&) = delete;

private:
	static constexpr int kRgb = 3;
	static constexpr int kSwatches = GameOffsets::ColourSelect::kSwatches;

	uint8_t* m_targets[kSwatches] = {};
	uint8_t m_saved[kSwatches][kRgb] = {};
};
