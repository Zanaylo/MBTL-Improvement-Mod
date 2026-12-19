#include "Palette/BasePals.h"

#include "Addons/AddonManager.h"
#include "Core/info.h"
#include "Core/utils.h"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr int kMaxChara = 128;
constexpr int kMaxSets = 8;

struct Entry
{
	std::vector<uint8_t> owned;
	const uint8_t* data = nullptr;
	size_t size = 0;
	bool looked = false;
};

Entry g_entries[kMaxChara][kMaxSets] = {};

bool FileStem(int chara, int sub, bool upper, char* out, int size)
{
	const int written = sub > 0
		? sprintf_s(out, size, upper ? "CHR%03d_P%d" : "chr%03d_p%d", chara, sub)
		: sprintf_s(out, size, upper ? "CHR%03d" : "chr%03d", chara);

	return written > 0;
}

bool LoadFromFolder(const std::string& folder, const char* fileName, Entry& entry)
{
	const std::string path = folder + "\\" + fileName;

	if (!ReadWholeFile(path, entry.owned) || entry.owned.empty())
		return false;

	entry.data = entry.owned.data();
	entry.size = entry.owned.size();
	return true;
}

bool LoadFromSubfolders(const std::string& root, const char* fileName, Entry& entry)
{
	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((root + "\\*").c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return false;

	bool loaded = false;

	do
	{
		if (found.cFileName[0] == '.' || (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			continue;

		const std::string folder = root + "\\" + found.cFileName + "\\BasePals";

		if (LoadFromFolder(folder, fileName, entry))
		{
			loaded = true;
			break;
		}
	}
	while (FindNextFileA(search, &found) != 0);

	FindClose(search);
	return loaded;
}

bool LoadFromDisk(int chara, int sub, Entry& entry)
{
	char stem[24] = {};

	if (!FileStem(chara, sub, false, stem, sizeof(stem)))
		return false;

	const std::string fileName = std::string(stem) + ".png";

	if (LoadFromFolder(GetModAssetPath("BasePals"), fileName.c_str(), entry))
		return true;

	for (const std::string& addonFolder : AddonManager::EnabledFolders())
	{
		if (LoadFromFolder(addonFolder + "\\BasePals", fileName.c_str(), entry))
			return true;
	}

	return LoadFromSubfolders(GetModRootPath("Packs"), fileName.c_str(), entry);
}

#if MBTL_IM_HAS_EMBEDS
bool LoadFromResource(int chara, int sub, Entry& entry)
{
	char name[24] = {};

	if (!FileStem(chara, sub, true, name, sizeof(name)))
		return false;

	const HMODULE module = GetModModuleHandle();
	const HRSRC found = module != nullptr ? FindResourceA(module, name, MAKEINTRESOURCEA(10)) : nullptr;

	if (found == nullptr)
		return false;

	const DWORD size = SizeofResource(module, found);
	const HGLOBAL loaded = LoadResource(module, found);
	const void* const data = loaded != nullptr ? LockResource(loaded) : nullptr;

	if (data == nullptr || size == 0)
		return false;

	entry.data = static_cast<const uint8_t*>(data);
	entry.size = size;
	return true;
}
#endif

}

bool BasePals::Has(int chara, int sub)
{
	const uint8_t* data = nullptr;
	size_t size = 0;

	return Get(chara, sub, data, size);
}

bool BasePals::Get(int chara, int sub, const uint8_t*& outData, size_t& outSize)
{
	outData = nullptr;
	outSize = 0;

	if (chara < 0 || chara >= kMaxChara || sub < 0 || sub >= kMaxSets)
		return false;

	Entry& entry = g_entries[chara][sub];

	if (!entry.looked)
	{
		entry.looked = true;

		if (!LoadFromDisk(chara, sub, entry))
		{
#if MBTL_IM_HAS_EMBEDS
			LoadFromResource(chara, sub, entry);
#endif
		}
	}

	if (entry.data == nullptr)
		return false;

	outData = entry.data;
	outSize = entry.size;
	return true;
}
