#include "Palette/PaletteLibrary.h"

#include "Core/utils.h"
#include "Palette/Characters.h"
#include "Palette/PaletteFile.h"
#include "Palette/PalettePair.h"

#include <windows.h>

#include <algorithm>
#include <vector>

namespace {

constexpr int kShelves = 2;

struct File
{
	std::string name;
	uint64_t created;
};

struct Shelf
{
	int chara = -1;
	std::vector<File> files;
};

Shelf g_shelves[kShelves];
int g_next = 0;

uint64_t TimeOf(const FILETIME& time)
{
	return (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

void Fill(Shelf& shelf, int chara)
{
	shelf.chara = chara;
	shelf.files.clear();

	if (chara < 0)
		return;

	const std::string folder = PaletteLibrary::FolderFor(chara);
	CreateDirectoryTree(folder);

	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((folder + "\\*" + PaletteFile::kExtension).c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return;

	do
	{
		const bool listed = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
			!PalettePair::IsCompanion(chara, found.cFileName);

		if (listed)
			shelf.files.push_back({ found.cFileName, TimeOf(found.ftCreationTime) });
	} while (FindNextFileA(search, &found));

	FindClose(search);
	std::sort(shelf.files.begin(), shelf.files.end(),
		[](const File& a, const File& b) { return a.name < b.name; });
}

Shelf& ShelfFor(int chara)
{
	for (Shelf& shelf : g_shelves)
	{
		if (shelf.chara == chara)
			return shelf;
	}

	Shelf& fresh = g_shelves[g_next];
	g_next = (g_next + 1) % kShelves;

	Fill(fresh, chara);
	return fresh;
}

}

std::string PaletteLibrary::FolderFor(int chara)
{
	return GetModRootPath("Palettes\\") + Characters::Name(chara);
}

std::string PaletteLibrary::PathOf(int chara, const char* file)
{
	const int main = Characters::MainOf(chara);
	const bool besideMain = main >= 0 && PaletteFile::IsCompanion(file);

	return FolderFor(besideMain ? main : chara) + "\\" + file;
}

void PaletteLibrary::Forget()
{
	for (Shelf& shelf : g_shelves)
		shelf = Shelf();
}

void PaletteLibrary::Rescan(int chara)
{
	Fill(ShelfFor(chara), chara);
}

int PaletteLibrary::GetCount(int chara)
{
	return chara < 0 ? 0 : static_cast<int>(ShelfFor(chara).files.size());
}

const char* PaletteLibrary::GetName(int chara, int index)
{
	if (index < 0 || index >= GetCount(chara))
		return "";

	return ShelfFor(chara).files[index].name.c_str();
}

uint64_t PaletteLibrary::GetCreated(int chara, int index)
{
	if (index < 0 || index >= GetCount(chara))
		return 0;

	return ShelfFor(chara).files[index].created;
}
