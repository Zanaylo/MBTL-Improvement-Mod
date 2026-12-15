#include "Palette/CharacterFaces.h"

#include "Core/DdsImage.h"
#include "Core/PngImage.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameAssets.h"
#include "Game/GameOffsets.h"
#include "Palette/Characters.h"

#include <windows.h>

#include <vector>

namespace {

constexpr const char* kFolder = "Cache\\Faces";

bool g_tried[Characters::kCount] = {};
std::string g_paths[Characters::kCount];

bool Extract(int chara, const std::string& path)
{
	const std::string asset = Formatted(GameOffsets::ReplayList::kFaceFormat, chara);
	std::vector<uint8_t> blob;
	std::vector<uint8_t> pixels;
	std::vector<uint8_t> png;
	int width = 0;
	int height = 0;

	if (!GameAssets::Read(asset.c_str(), blob) || !DdsImage::Decode(blob, width, height, pixels))
	{
		LOG("CharacterFaces: %s could not be read", asset.c_str());
		return false;
	}

	return CreateDirectoryTree(GetModRootPath(kFolder)) && PngImage::Encode(width, height, pixels, png) &&
		WriteWholeFile(path, png);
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
