#pragma once

#include "Palette/PaletteFile.h"

#include <cstdint>
#include <string>
#include <vector>

namespace PaletteCatalog
{
	struct Folder
	{
		int chara;
		std::string name;
		std::string path;
	};

	struct Palette
	{
		std::string file;
		std::string title;
		uint64_t created = 0;
		PaletteFile::Info info;
		std::vector<uint8_t> pages[PaletteFile::kSubPalettes];
		uint8_t subMask = 0;
		std::string companionTitle;
		std::vector<uint8_t> companion;
	};

	struct Character
	{
		int chara;
		std::string name;
		std::vector<Palette> palettes;
	};

	std::vector<Character> Read(const std::vector<Folder>& folders);
}
