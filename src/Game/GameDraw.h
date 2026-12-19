#pragma once

#include <cstdint>

namespace GameDraw
{
	constexpr int kCurrentFont = -1;
	constexpr int kFullScale = 100;

	enum Align
	{
		Align_Left = 0,
		Align_Centre = 1,
		Align_Right = 2
	};

	struct Style
	{
		int font = kCurrentFont;
		int scale = kFullScale;
	};

	bool Text(Align align, int x, int y, const char* text, uint32_t colour, int layer, Style style = {});
}
