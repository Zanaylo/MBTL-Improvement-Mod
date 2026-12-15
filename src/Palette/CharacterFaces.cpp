#include "Palette/CharacterFaces.h"

#include "Core/DdsImage.h"
#include "Core/ImageDecode.h"
#include "Core/PngImage.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameAssets.h"
#include "Game/GameOffsets.h"
#include "Palette/BasePals.h"
#include "Palette/CardCrops.h"
#include "Palette/CharacterPortrait.h"
#include "Palette/Characters.h"

#include <windows.h>

#include <vector>

namespace {

constexpr const char* kFolder = "Cache\\Portraits";
constexpr int kCharacterSet = 0;

bool g_tried[Characters::kCount] = {};
std::string g_paths[Characters::kCount];

bool FromPlate(int chara, BgraImage& out)
{
	const std::string asset = Formatted(GameOffsets::ReplayList::kPlateFormat,
		GameOffsets::ReplayList::kFirstCharacterPlate + chara);
	std::vector<uint8_t> blob;
	BgraImage plate;

	return GameAssets::Read(asset.c_str(), blob) && DdsImage::Decode(blob, plate.width, plate.height, plate.pixels) &&
		CharacterPortrait::FromPlate(plate, out);
}

bool FromSheet(int chara, BgraImage& out)
{
	const uint8_t* data = nullptr;
	size_t size = 0;

	if (!BasePals::Get(chara, kCharacterSet, data, size))
		return false;

	const std::vector<uint8_t> blob(data, data + size);
	std::vector<uint8_t> indices;
	BgraImage sheet;
	int width = 0;
	int height = 0;

	return PngImage::DecodeIndices(blob, width, height, indices) && ImageDecode::Decode(blob, sheet) &&
		CharacterPortrait::FromSheet(sheet, indices, CardCrops::Of(chara, width, height), out);
}

bool Save(const BgraImage& face, const std::string& path)
{
	std::vector<uint8_t> png;

	return CreateDirectoryTree(GetModRootPath(kFolder)) &&
		PngImage::Encode(face.width, face.height, face.pixels, png) && WriteWholeFile(path, png);
}

bool Extract(int chara, const std::string& path)
{
	BgraImage face;

	if (!FromPlate(chara, face) && !FromSheet(chara, face))
	{
		LOG("CharacterFaces: no picture for %s", Characters::Name(chara));
		return false;
	}

	return Save(face, path);
}

}

const std::string& CharacterFaces::PathOf(int chara)
{
	static const std::string none;

	if (chara < 0 || chara >= Characters::kCount)
		return none;

	if (g_tried[chara] || !GameAssets::IsAvailable())
		return g_paths[chara];

	g_tried[chara] = true;
	const std::string path = GetModRootPath(std::string(kFolder) + Formatted("\\chr%03d.png", chara));

	if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES || Extract(chara, path))
		g_paths[chara] = path;

	return g_paths[chara];
}
