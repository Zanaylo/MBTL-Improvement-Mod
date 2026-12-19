#include "Palette/PaletteTwins.h"

#include "Core/Json.h"
#include "Core/TextFile.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Palette/Characters.h"
#include "Palette/PaletteLibrary.h"

#include <Windows.h>

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

constexpr const char* kStoreFile = "Config\\MatchingPalettes.json";

struct Pair
{
	int chara;
	std::string file;
	std::string twinFile;
};

std::vector<Pair> g_pairs;
bool g_loaded = false;

bool SameFile(const std::string& a, const std::string& b)
{
	return _stricmp(a.c_str(), b.c_str()) == 0;
}

bool Holds(const Pair& pair, int chara, const std::string& file)
{
	return SameFile(pair.chara == chara ? pair.file : pair.twinFile, file);
}

void ReadPair(const Json::Value& value)
{
	for (int chara = 0; chara < Characters::kCount; ++chara)
	{
		const int twin = Characters::TwinOf(chara);

		if (twin < chara)
			continue;

		const std::string file = value.MemberString(Characters::Name(chara));
		const std::string twinFile = value.MemberString(Characters::Name(twin));

		if (!file.empty() && !twinFile.empty())
			g_pairs.push_back({ chara, file, twinFile });
	}
}

void EnsureLoaded()
{
	if (g_loaded)
		return;

	g_loaded = true;
	g_pairs.clear();

	Json::Value root;

	if (!Json::Parse(TextFile::ReadAll(GetModRootPath(kStoreFile)), root))
		return;

	const Json::Value* const pairs = root.Find("pairs");

	for (size_t i = 0; pairs != nullptr && i < pairs->Count(); ++i)
	{
		if (pairs->At(i)->IsObject())
			ReadPair(*pairs->At(i));
	}
}

bool Save()
{
	std::string out = "{\"pairs\":[";

	for (size_t i = 0; i < g_pairs.size(); ++i)
	{
		const Pair& pair = g_pairs[i];

		if (i > 0)
			out.push_back(',');

		out += "{" + Json::Quote(Characters::Name(pair.chara)) + ":" + Json::Quote(pair.file) + "," +
			Json::Quote(Characters::Name(Characters::TwinOf(pair.chara))) + ":" + Json::Quote(pair.twinFile) + "}";
	}

	if (TextFile::WriteReplacing(GetModRootPath(kStoreFile), out + "]}"))
		return true;

	LOG("matching palettes: %s could not be written", kStoreFile);
	return false;
}

bool Drop(int chara, const std::string& file)
{
	const auto gone = std::remove_if(g_pairs.begin(), g_pairs.end(),
		[chara, &file](const Pair& pair) { return Holds(pair, chara, file); });

	if (gone == g_pairs.end())
		return false;

	g_pairs.erase(gone, g_pairs.end());
	return true;
}

}

std::string PaletteTwins::Of(int chara, const std::string& file)
{
	if (Characters::TwinOf(chara) < 0 || file.empty())
		return std::string();

	EnsureLoaded();

	for (const Pair& pair : g_pairs)
	{
		if (Holds(pair, chara, file))
			return pair.chara == chara ? pair.twinFile : pair.file;
	}

	return std::string();
}

std::string PaletteTwins::PathOf(int chara, const std::string& file)
{
	const std::string twinFile = Of(chara, file);

	if (twinFile.empty())
		return std::string();

	const std::string path = PaletteLibrary::PathOf(Characters::TwinOf(chara), twinFile.c_str());
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES ? path : std::string();
}

bool PaletteTwins::Link(int chara, const std::string& file, const std::string& twinFile)
{
	const int twin = Characters::TwinOf(chara);

	if (twin < 0 || file.empty())
		return false;

	EnsureLoaded();
	Drop(chara, file);

	if (!twinFile.empty())
	{
		Drop(twin, twinFile);
		g_pairs.push_back(chara < twin ? Pair{ chara, file, twinFile } : Pair{ twin, twinFile, file });
	}

	return Save();
}

void PaletteTwins::LinkIfFree(int chara, const std::string& file, const std::string& twinFile)
{
	if (Of(chara, file).empty() && Of(Characters::TwinOf(chara), twinFile).empty())
		Link(chara, file, twinFile);
}

void PaletteTwins::Forget(int chara, const std::string& file)
{
	if (Characters::TwinOf(chara) < 0)
		return;

	EnsureLoaded();

	if (Drop(chara, file))
		Save();
}

void PaletteTwins::Reload()
{
	g_loaded = false;
}
