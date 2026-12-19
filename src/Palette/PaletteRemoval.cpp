#include "Palette/PaletteRemoval.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Palette/Characters.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteFile.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PalettePair.h"
#include "Palette/PaletteTwins.h"

#include <Windows.h>

#include <cstring>

namespace {

bool Exists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

}

bool PaletteRemoval::Remove(int chara, const std::string& file)
{
	const std::string path = PaletteLibrary::PathOf(chara, file.c_str());

	if (!Exists(path) || !MoveToRecycleBin(path))
	{
		LOG("palette library: '%s' of %s could not be moved to the Recycle Bin", file.c_str(),
			Characters::Name(chara));
		return false;
	}

	if (PalettePair::HasCompanion(chara, file.c_str()))
		MoveToRecycleBin(PaletteLibrary::PathOf(chara, PaletteFile::CompanionOf(file).c_str()));

	if (_stricmp(PaletteChoice::Remembered(chara), file.c_str()) == 0)
		PaletteChoice::Forget(chara);

	PaletteTwins::Forget(chara, file);
	PaletteLibrary::Rescan(chara);

	LOG("palette library: moved '%s' of %s to the Recycle Bin", file.c_str(), Characters::Name(chara));
	return true;
}
