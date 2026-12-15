#pragma once

#include "Core/ImageOps.h"

#include <string>

namespace StageCardCells
{
	constexpr int kStockSheets = 2;

	struct Cell
	{
		int sheet;
		ImageOps::Rect art;
	};

	bool Locate(int card, Cell& out);
	std::string SheetPath(int sheet);
}
