#pragma once

#include "Palette/PaletteFile.h"

#include <string>

namespace PalettePair
{
	bool IsCompanion(int chara, const char* file);
	bool HasCompanion(int chara, const char* file);

	bool AttachFile(int chara, const std::string& file, const std::string& partnerFile, std::string& outTitle);
	bool AttachOriginal(int chara, const std::string& file, std::string& outTitle);

	bool KeepWorn(int seat, const std::string& file, const PaletteFile::Info& mainInfo);
}
