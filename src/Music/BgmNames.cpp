#include "Music/BgmNames.h"

#include "Core/IniStore.h"
#include "Core/utils.h"
#include "Music/BgmLibrary.h"
#include "Music/BgmTable.h"

#include <Windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

namespace {

struct BgmTitleEntry
{
	const char* file;
	const char* title;
};

#include "Music/BgmTitles.inc"

constexpr size_t kSectionBytes = 8192;

std::unordered_map<std::string, std::string> g_titleOverrides;
std::unordered_map<int, std::string> g_slotOverrides;
bool g_loaded = false;

std::string IniPath()
{
	return GetModRootPath("bgm_names.ini");
}

bool ReadSection(const char* section, const std::string& path, std::string& out)
{
	out.assign(kSectionBytes, '\0');

	const DWORD written = Ini::GetSection(section, &out[0], static_cast<DWORD>(out.size()), path.c_str());

	if (written == 0)
		return false;

	out.resize(written);
	return true;
}

void ForEachPair(const std::string& section, void (*visit)(const char*, const char*))
{
	const char* cursor = section.c_str();
	const char* const end = cursor + section.size();

	while (cursor < end && *cursor != '\0')
	{
		const char* const separator = strchr(cursor, '=');

		if (separator != nullptr)
		{
			const std::string key(cursor, separator - cursor);
			visit(key.c_str(), separator + 1);
		}

		cursor += strlen(cursor) + 1;
	}
}

void AddTitleOverride(const char* key, const char* value)
{
	g_titleOverrides[key] = value;
}

void AddSlotOverride(const char* key, const char* value)
{
	g_slotOverrides[atoi(key)] = value;
}

const char* LookupGenerated(const char* file)
{
	for (const BgmTitleEntry& entry : kBgmTitles)
	{
		if (_stricmp(entry.file, file) == 0)
			return entry.title;
	}

	return "";
}

bool DescribeLibraryTrack(int id, char* out, int size)
{
	const BgmLibrary::Track* const track = BgmLibrary::Get(id);

	if (track == nullptr)
	{
		out[0] = '\0';
		return false;
	}

	if (track->tag[0] != '\0')
		sprintf_s(out, size, "%s (%s)", track->title, track->tag);
	else
		strncpy_s(out, size, track->title, _TRUNCATE);

	return true;
}

}

void BgmNames::Load()
{
	g_titleOverrides.clear();
	g_slotOverrides.clear();
	g_loaded = true;

	const std::string path = IniPath();
	std::string section;

	if (ReadSection("Titles", path, section))
		ForEachPair(section, &AddTitleOverride);

	if (ReadSection("Slots", path, section))
		ForEachPair(section, &AddSlotOverride);
}

const char* BgmNames::Title(const char* file)
{
	if (file == nullptr || file[0] == '\0')
		return "";

	if (!g_loaded)
		Load();

	const auto found = g_titleOverrides.find(file);

	if (found != g_titleOverrides.end())
		return found->second.c_str();

	return LookupGenerated(file);
}

bool BgmNames::Describe(int id, char* out, int size)
{
	if (out == nullptr || size <= 0)
		return false;

	if (!g_loaded)
		Load();

	if (BgmLibrary::IsLibraryId(id))
		return DescribeLibraryTrack(id, out, size);

	const auto slot = g_slotOverrides.find(id);

	if (slot != g_slotOverrides.end())
	{
		strncpy_s(out, size, slot->second.c_str(), _TRUNCATE);
		return true;
	}

	BgmTable::Entry entry = {};

	if (!BgmTable::Read(id, entry) || !entry.present)
	{
		out[0] = '\0';
		return false;
	}

	const char* const title = Title(entry.file);
	strncpy_s(out, size, title[0] != '\0' ? title : entry.file, _TRUNCATE);
	return true;
}
