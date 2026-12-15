#include "Palette/CardCrops.h"

#include "Palette/Characters.h"

#include <algorithm>

namespace {

struct Square
{
	int x;
	int y;
	int side;
};

// Head and shoulders of the clearest pose on each base sheet, picked by eye. A sheet has its colour grid in the top
// left 166 pixels and an index strip on row 0, so no square touches them. Number 7 has no sheet.
constexpr Square kSquares[Characters::kCount] = {
	{ 870, 400, 156 },
	{ 13, 470, 150 },
	{ 402, 467, 156 },
	{ 186, 2, 156 },
	{ 184, 77, 150 },
	{ 639, 422, 160 },
	{ 167, 2, 166 },
	{ 0, 0, 0 },
	{ 310, 148, 156 },
	{ 233, 64, 170 },
	{ 498, 427, 160 },
	{ 177, 2, 150 },
	{ 197, 368, 156 },
	{ 167, 2, 146 },
	{ 300, 77, 156 },
	{ 197, 410, 156 },
	{ 221, 90, 150 },
	{ 168, 14, 150 },
	{ 220, 2, 156 },
	{ 243, 14, 130 },
	{ 305, 97, 150 },
	{ 534, 2, 156 },
	{ 252, 2, 176 },
};

bool Fits(const Square& square, int width, int height)
{
	return square.side > 0 && square.x + square.side <= width && square.y + square.side <= height;
}

SheetSamples::Rect BottomLeft(int width, int height)
{
	const int side = (std::min)(width, height / 2);
	return { 0, height - side, side, side };
}

}

SheetSamples::Rect CardCrops::Of(int chara, int sheetWidth, int sheetHeight)
{
	if (chara < 0 || chara >= Characters::kCount || !Fits(kSquares[chara], sheetWidth, sheetHeight))
		return BottomLeft(sheetWidth, sheetHeight);

	const Square& square = kSquares[chara];
	return { square.x, square.y, square.side, square.side };
}
