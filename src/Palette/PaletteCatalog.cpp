#include "Palette/PaletteCatalog.h"

#include "Palette/Characters.h"
#include "Palette/PalettePair.h"

#include <Windows.h>

#include <memory>

namespace {

uint64_t TimeOf(const FILETIME& time)
{
	return (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

void ReadCompanion(const std::string& path, PaletteCatalog::Palette& palette)
{
	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES || !PaletteFile::Load(path, *content))
		return;

	palette.companionTitle = content->info.name;
	palette.companion.assign(content->pages[0], content->pages[0] + PaletteFile::kBytes);
}

void ReadPalette(const std::string& folder, const char* file, uint64_t created, PaletteCatalog::Character& out)
{
	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (!PaletteFile::Load(folder + "\\" + file, *content))
		return;

	PaletteCatalog::Palette palette;

	palette.file = file;
	palette.created = created;
	palette.info = content->info;
	palette.title = content->info.name;
	palette.subMask = content->subMask;

	for (int sub = 0; sub < PaletteFile::kSubPalettes; ++sub)
	{
		if ((content->subMask & (1u << sub)) != 0)
			palette.pages[sub].assign(content->pages[sub], content->pages[sub] + PaletteFile::kBytes);
	}

	if (Characters::PartnerOf(out.chara) >= 0)
		ReadCompanion(PaletteFile::CompanionOf(folder + "\\" + file), palette);

	out.palettes.push_back(std::move(palette));
}

void ReadFolder(const PaletteCatalog::Folder& folder, PaletteCatalog::Character& out)
{
	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((folder.path + "\\*" + PaletteFile::kExtension).c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return;

	do
	{
		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
			!PalettePair::IsCompanion(folder.chara, found.cFileName))
			ReadPalette(folder.path, found.cFileName, TimeOf(found.ftCreationTime), out);
	}
	while (FindNextFileA(search, &found));

	FindClose(search);
}

}

std::vector<PaletteCatalog::Character> PaletteCatalog::Read(const std::vector<Folder>& folders)
{
	std::vector<Character> characters;

	for (const Folder& folder : folders)
	{
		Character character = { folder.chara, folder.name, {} };

		ReadFolder(folder, character);
		characters.push_back(std::move(character));
	}

	return characters;
}
