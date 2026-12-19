#include "Stages/StageIcons.h"

#include "Addons/AddonManager.h"
#include "Core/Settings.h"
#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Stages/StageCardArt.h"
#include "Stages/StageLibrary.h"

#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace {

constexpr const char* kUserRoot = "Assets\\StageIcons\\";
constexpr const char* kUserSuffix = " Stage icons";
constexpr const char* kResourceName = "STAGE_ICONS";
constexpr const char* kResourceType = "STAGEICONS";
constexpr char kMagic[] = { 'S', 'I', 'C', 'N' };
constexpr uint32_t kVersion = 1;
constexpr size_t kVersionAt = 4;
constexpr size_t kStampAt = 8;
constexpr size_t kCountAt = 12;
constexpr size_t kHeader = 16;
constexpr size_t kIndexTail = 2 * sizeof(uint32_t);
constexpr const char* kSection = "StageIcons";
constexpr const char* kStampKey = "Bundle";
constexpr const char* kPackedCard = "thumbnail.dds";
constexpr const char* kUserCard = "thumbnail.png";
constexpr const char* kUserPictures[] = { "thumbnail.png", "vs_background.png", "menu_background.png" };

struct Card
{
	const uint8_t* data = nullptr;
	size_t size = 0;
};

struct Pack
{
	bool read = false;
	uint32_t stamp = 0;
	std::vector<uint8_t> owned;
	std::map<std::string, Card> cards;
};

Pack g_pack;

uint32_t Dword(const uint8_t* at)
{
	uint32_t value = 0;
	std::memcpy(&value, at, sizeof(value));
	return value;
}

std::string Folded(const std::string& text)
{
	std::string out;

	for (const char c : text)
	{
		const unsigned char byte = static_cast<unsigned char>(c);
		if (byte < 0x80 && std::isalnum(byte) != 0)
			out += static_cast<char>(std::tolower(byte));
	}

	return out;
}

std::string Lowered(const std::string& text)
{
	std::string out = text;

	for (char& c : out)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

	return out;
}

bool Exists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool Written(const std::string& path, FILETIME& out)
{
	WIN32_FILE_ATTRIBUTE_DATA data = {};

	if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data))
		return false;

	out = data.ftLastWriteTime;
	return true;
}

bool DiskPack(std::vector<uint8_t>& out)
{
	if (ReadWholeFile(GetModAssetPath("StageIcons\\stage-icons.pack"), out, kHeader))
		return true;

	for (const std::string& addonFolder : AddonManager::EnabledFolders())
	{
		if (ReadWholeFile(addonFolder + "\\StageIcons\\stage-icons.pack", out, kHeader))
			return true;
	}

	out.clear();
	return false;
}

#if MBTL_IM_HAS_EMBEDS
bool Resource(const uint8_t*& data, size_t& size)
{
	const HMODULE module = GetModModuleHandle();
	const HRSRC found = module == nullptr ? nullptr : FindResourceA(module, kResourceName, kResourceType);
	const HGLOBAL loaded = found == nullptr ? nullptr : LoadResource(module, found);

	if (loaded == nullptr)
		return false;

	data = static_cast<const uint8_t*>(LockResource(loaded));
	size = SizeofResource(module, found);
	return data != nullptr && size >= kHeader;
}
#endif

void ReadIndex(const uint8_t* data, size_t size)
{
	const uint32_t count = Dword(data + kCountAt);
	size_t at = kHeader;

	for (uint32_t i = 0; i < count; ++i)
	{
		if (at >= size || at + 1 + data[at] + kIndexTail > size)
			return;

		const size_t length = data[at];
		const std::string key(reinterpret_cast<const char*>(data + at + 1), length);
		const uint32_t offset = Dword(data + at + 1 + length);
		const uint32_t bytes = Dword(data + at + 1 + length + sizeof(uint32_t));

		at += 1 + length + kIndexTail;

		if (offset > size || bytes > size - offset)
			continue;

		g_pack.cards[key] = Card{ data + offset, bytes };
	}
}

const Pack& Bundle()
{
	if (g_pack.read)
		return g_pack;

	g_pack.read = true;

	const uint8_t* data = nullptr;
	size_t size = 0;

	if (DiskPack(g_pack.owned))
	{
		data = g_pack.owned.data();
		size = g_pack.owned.size();
	}
#if MBTL_IM_HAS_EMBEDS
	else if (!Resource(data, size))
	{
		LOG("StageIcons: the mod carries no stage card pack");
		return g_pack;
	}
#else
	else
	{
		LOG("StageIcons: the mod carries no stage card pack");
		return g_pack;
	}
#endif

	if (std::memcmp(data, kMagic, sizeof(kMagic)) != 0 || Dword(data + kVersionAt) != kVersion)
	{
		LOG("StageIcons: the mod carries no stage card pack");
		g_pack.owned.clear();
		return g_pack;
	}

	ReadIndex(data, size);
	g_pack.stamp = Dword(data + kStampAt);
	LOG("StageIcons: the mod carries %u stage card(s), stamp %08x", static_cast<unsigned>(g_pack.cards.size()),
		g_pack.stamp);
	return g_pack;
}

const Card* Bundled(FbGameFolder::Game game, const std::string& source)
{
	const std::map<std::string, Card>& cards = Bundle().cards;
	const auto found = cards.find(Lowered(std::string(FbGameFolder::Short(game)) + "/" + source));
	return found == cards.end() ? nullptr : &found->second;
}

std::string WithoutTag(FbGameFolder::Game game, const std::string& name)
{
	const std::string tag = FbGameFolder::Tag(game);
	const bool tagged = !tag.empty() && name.size() > tag.size() &&
		_stricmp(name.c_str() + name.size() - tag.size(), tag.c_str()) == 0;

	return tagged ? name.substr(0, name.size() - tag.size()) : name;
}

std::string UserFolder(FbGameFolder::Game game, const std::string& name)
{
	const std::string root = GetModRootPath(kUserRoot) + FbGameFolder::Short(game) + kUserSuffix + "\\";
	const std::string wanted = Folded(WithoutTag(game, name));

	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((root + "*").c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return std::string();

	std::string match;

	do
	{
		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && found.cFileName[0] != '.' &&
			Folded(found.cFileName) == wanted)
		{
			match = root + found.cFileName;
		}
	} while (match.empty() && FindNextFileA(search, &found));

	FindClose(search);
	return match.empty() || !Exists(match + "\\" + kUserCard) ? std::string() : match;
}

bool Newer(const std::string& from, const std::string& to)
{
	FILETIME source = {};
	FILETIME target = {};

	if (!Written(from, source))
		return false;

	return !Written(to, target) || CompareFileTime(&source, &target) > 0;
}

int CopyNewer(const std::string& from, const std::string& target)
{
	int copied = 0;

	for (const char* picture : kUserPictures)
	{
		const std::string source = from + "\\" + picture;
		const std::string destination = target + "\\" + picture;

		if (Newer(source, destination) && CopyFileA(source.c_str(), destination.c_str(), FALSE))
			++copied;
	}

	return copied;
}

bool HasThumbnail(const std::string& target)
{
	return Exists(target + "\\" + kUserCard) || Exists(target + "\\" + kPackedCard);
}

bool WriteBundled(FbGameFolder::Game game, const std::string& source, const std::string& target)
{
	const Card* const card = Bundled(game, source);
	return card != nullptr && WriteWholeFile(target + "\\" + kPackedCard, card->data, card->size);
}

uint32_t StoredStamp()
{
	return static_cast<uint32_t>(std::strtoul(g_settings.stageIconBundle.c_str(), nullptr, 16));
}

void RememberStamp(uint32_t stamp)
{
	char value[16] = {};
	sprintf_s(value, "%08x", stamp);
	g_settings.stageIconBundle = value;
	Settings::SaveString(kSection, kStampKey, value);
}

bool RefreshEntry(const StageLibrary::Entry& entry, bool bundleChanged)
{
	const FbGameFolder::Game game = FbGameFolder::FromName(entry.game.c_str());
	if (game == FbGameFolder::Game_None)
		return false;

	const std::string target = StageLibrary::FolderOf(entry.number);
	const bool hadCard = HasThumbnail(target);

	StageCardArt::Apply(game, entry.name, target);

	if (StageIcons::Apply(game, entry.folder, entry.name, target))
		return true;

	const bool packed = !Exists(target + "\\" + kUserCard) && Exists(target + "\\" + kPackedCard);
	if (bundleChanged && packed)
		return WriteBundled(game, entry.folder, target);

	return !hadCard && HasThumbnail(target);
}

}

bool StageIcons::Apply(FbGameFolder::Game game, const std::string& source, const std::string& name,
	const std::string& target)
{
	if (game == FbGameFolder::Game_None)
		return false;

	const std::string user = UserFolder(game, name);
	if (!user.empty())
		return CopyNewer(user, target) > 0;

	if (HasThumbnail(target))
		return false;

	return WriteBundled(game, source, target);
}

void StageIcons::Refresh()
{
	const uint32_t stamp = Bundle().stamp;
	const bool bundleChanged = stamp != 0 && stamp != StoredStamp();

	std::vector<StageLibrary::Entry> entries;
	StageLibrary::Snapshot(entries);

	int refreshed = 0;
	for (const StageLibrary::Entry& entry : entries)
	{
		if (!entry.removed && RefreshEntry(entry, bundleChanged))
			++refreshed;
	}

	if (bundleChanged)
		RememberStamp(stamp);

	if (refreshed > 0)
		LOG("StageIcons: %d installed stage(s) got a new card", refreshed);
}
