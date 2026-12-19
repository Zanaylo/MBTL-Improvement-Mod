#include "Palette/ExtendedLooks.h"

#include "Core/interfaces.h"
#include "Palette/Characters.h"
#include "Palette/ColourStep.h"
#include "Palette/PaletteFile.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PaletteOrder.h"
#include "Palette/PalettePair.h"
#include "Palette/PaletteTwins.h"

#include <Windows.h>

#include <algorithm>
#include <cstdint>

namespace {

struct File
{
	std::string name;
	uint64_t created;
};

std::vector<File> FilesOf(int chara)
{
	std::vector<File> files;

	if (chara < 0)
		return files;

	PaletteLibrary::Rescan(chara);

	for (int i = 0; i < PaletteLibrary::GetCount(chara); ++i)
		files.push_back({ PaletteLibrary::GetName(chara, i), PaletteLibrary::GetCreated(chara, i) });

	const PaletteOrder::Order order = PaletteOrder::Current();

	std::sort(files.begin(), files.end(), [order](const File& a, const File& b)
	{
		return PaletteOrder::Before(order, a.name.c_str(), a.created, b.name.c_str(), b.created);
	});

	return files;
}

std::string TwinFile(int chara, const std::string& file)
{
	const bool matched = g_settings.paletteMatchMaids && !PaletteTwins::PathOf(chara, file).empty();
	return matched ? PaletteTwins::Of(chara, file) : std::string();
}

std::string PartnerFile(int chara, const std::string& file)
{
	if (PalettePair::HasCompanion(chara, file.c_str()))
		return PaletteFile::CompanionOf(file);

	return TwinFile(chara, file);
}

bool FileExists(int chara, const std::string& file)
{
	if (file.empty())
		return true;

	return chara >= 0 &&
		GetFileAttributesA(PaletteLibrary::PathOf(chara, file.c_str()).c_str()) != INVALID_FILE_ATTRIBUTES;
}

}

std::vector<CharaLook::Look> ExtendedLooks::List(int picked)
{
	const int first = Characters::MemberOf(picked, 0);
	const int second = Characters::MemberOf(picked, 1);
	std::vector<CharaLook::Look> looks;

	for (const File& file : FilesOf(first))
	{
		CharaLook::Look look = { { file.name, std::string() } };
		Complete(picked, look);
		looks.push_back(look);
	}

	if (second < 0 || Characters::TwinOf(first) != second)
		return looks;

	for (const File& file : FilesOf(second))
	{
		if (TwinFile(second, file.name).empty())
			looks.push_back({ { std::string(), file.name } });
	}

	return looks;
}

int ExtendedLooks::SlotOf(const std::vector<CharaLook::Look>& looks, const CharaLook::Look& look)
{
	for (size_t i = 0; i < looks.size(); ++i)
	{
		if (CharaLook::Same(looks[i], look))
			return static_cast<int>(i) + 1;
	}

	return ColourStep::kNoExtended;
}

void ExtendedLooks::Complete(int picked, CharaLook::Look& look)
{
	const int second = Characters::MemberOf(picked, 1);

	if (second < 0 || CharaLook::IsStock(look))
		return;

	if (look.files[1].empty())
		look.files[1] = PartnerFile(Characters::MemberOf(picked, 0), look.files[0]);
	else if (look.files[0].empty())
		look.files[0] = TwinFile(second, look.files[1]);
}

bool ExtendedLooks::Exists(int picked, const CharaLook::Look& look)
{
	return FileExists(Characters::MemberOf(picked, 0), look.files[0]) &&
		FileExists(Characters::MemberOf(picked, 1), look.files[1]);
}
