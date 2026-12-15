#include "Stages/StageCardCells.h"

#include "Game/GameOffsets.h"

#include <cstdio>

namespace {

namespace Cards = GameOffsets::Cards;

constexpr const char* kSheetFormat = "grpdat/CSel/stage_thumb%02d.dds";

}

bool StageCardCells::Locate(int card, Cell& out)
{
	if (card < 0 || card >= kStockSheets * Cards::kPerSheet)
		return false;

	const int local = card % Cards::kPerSheet;

	out.sheet = card / Cards::kPerSheet;
	out.art = { static_cast<int>(local % Cards::kPerRow * Cards::kCellWidth) + Cards::kArtX,
		static_cast<int>(local / Cards::kPerRow * Cards::kCellHeight) + Cards::kArtY, Cards::kArtWidth, Cards::kArtHeight };

	return true;
}

std::string StageCardCells::SheetPath(int sheet)
{
	char path[64] = {};
	sprintf_s(path, kSheetFormat, sheet);

	return path;
}
