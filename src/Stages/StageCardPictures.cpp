#include "Stages/StageCardPictures.h"

#include "Core/DdsImage.h"
#include "Core/PngImage.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameAssets.h"
#include "Game/GameOffsets.h"
#include "Stages/StageCardCells.h"

#include <windows.h>

#include <cstdio>
#include <vector>

namespace {

namespace Cards = GameOffsets::Cards;

constexpr const char* kFolder = "Cache\\StageCards";
constexpr const char* kFileFormat = "\\card%02d.png";
constexpr size_t kAlphaAt = 3;
constexpr size_t kChannels = 4;

bool g_tried[StageCardCells::kStockSheets] = {};

std::string FileOf(int card)
{
	char name[32] = {};
	sprintf_s(name, kFileFormat, card);

	return GetModRootPath(kFolder) + name;
}

bool Exists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool HasArt(const ImageOps::Image& image)
{
	for (size_t at = kAlphaAt; at < image.pixels.size(); at += kChannels)
	{
		if (image.pixels[at] != 0)
			return true;
	}

	return false;
}

bool ReadSheet(int sheet, ImageOps::Image& out)
{
	std::vector<uint8_t> blob;

	return GameAssets::Read(StageCardCells::SheetPath(sheet).c_str(), blob) &&
		DdsImage::Decode(blob, out.width, out.height, out.pixels);
}

bool LocateStock(int card, StageCardCells::Cell& out)
{
	return card < Cards::kStockFirstFree && StageCardCells::Locate(card, out);
}

bool WriteCard(const ImageOps::Image& sheet, int card)
{
	StageCardCells::Cell cell = {};

	if (!LocateStock(card, cell))
		return false;

	const ImageOps::Image art = ImageOps::Crop(sheet, cell.art);
	std::vector<uint8_t> png;

	return HasArt(art) && PngImage::Encode(art.width, art.height, art.pixels, png) && WriteWholeFile(FileOf(card), png);
}

void Extract(int sheet)
{
	ImageOps::Image image;

	if (!ReadSheet(sheet, image))
	{
		LOG("StageCardPictures: %s could not be read, so the game's stages show no card", StageCardCells::SheetPath(sheet).c_str());
		return;
	}

	CreateDirectoryTree(GetModRootPath(kFolder));

	int written = 0;

	for (int local = 0; local < Cards::kPerSheet; ++local)
		written += WriteCard(image, sheet * Cards::kPerSheet + local) ? 1 : 0;

	LOG("StageCardPictures: %d card(s) cut from %s (%dx%d)", written, StageCardCells::SheetPath(sheet).c_str(), image.width,
		image.height);
}

}

std::string StageCardPictures::PathOf(int card)
{
	StageCardCells::Cell cell = {};

	if (!LocateStock(card, cell))
		return std::string();

	const std::string path = FileOf(card);

	if (Exists(path))
		return path;

	if (g_tried[cell.sheet])
		return std::string();

	g_tried[cell.sheet] = true;
	Extract(cell.sheet);

	return Exists(path) ? path : std::string();
}
