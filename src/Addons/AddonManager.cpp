#include "Addons/AddonManager.h"

#include "Addons/AddonHostTable.h"
#include "Addons/AddonPaths.h"
#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/TextList.h"
#include "Core/logger.h"
#include "Core/utils.h"

#include <windows.h>

#include <algorithm>

namespace {

constexpr const char* kFolder = "Addons";
constexpr const char* kManifestFile = "addon.ini";
constexpr const char* kSection = "Addons";
constexpr const char* kOffKey = "Off";
constexpr char kListSeparator = '|';
constexpr const char* kListSeparators = "|";
constexpr DWORD kListBytes = 8192;
const char* const kPreviewNames[] = { "preview.png", "preview.jpg", "preview.jpeg" };

std::string FindPreview(const std::string& folder)
{
	for (const char* name : kPreviewNames)
	{
		const std::string candidate = folder + "\\" + name;
		const DWORD attributes = GetFileAttributesA(candidate.c_str());

		if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			return candidate;
	}

	return std::string();
}

struct Plugin
{
	HMODULE module;
	Uni2AddonShutdownFn shutdown;
};

std::vector<AddonManager::Record> g_records;
std::vector<std::string> g_enabledFolders;
std::vector<Plugin> g_plugins;
bool g_initialized = false;
bool g_needsRestart = false;

void RebuildEnabledFolders()
{
	g_enabledFolders.clear();

	for (const AddonManager::Record& record : g_records)
	{
		if (record.enabled)
			g_enabledFolders.push_back(record.folder);
	}
}

std::vector<std::string> DisabledIds()
{
	std::vector<char> text(kListBytes, 0);
	Ini::GetString(kSection, kOffKey, "", text.data(), kListBytes, Settings::IniPath().c_str());
	return TextList::Split(text.data(), kListSeparators);
}

void SaveDisabledIds()
{
	std::vector<std::string> off;

	for (const AddonManager::Record& record : g_records)
	{
		if (!record.enabled)
			off.push_back(record.manifest.id);
	}

	Settings::SaveString(kSection, kOffKey, TextList::Join(off, kListSeparator).c_str());
	RebuildEnabledFolders();
}

bool Contains(const std::vector<std::string>& ids, const std::string& id)
{
	return std::any_of(ids.begin(), ids.end(),
		[&id](const std::string& item) { return TextList::SameNoCase(item, id); });
}

std::vector<std::string> Folders(const std::string& root)
{
	std::vector<std::string> names;
	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((root + "\\*").c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return names;

	do
	{
		if (found.cFileName[0] != '.' && (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
			names.push_back(found.cFileName);
	}
	while (FindNextFileA(search, &found) != 0);

	FindClose(search);
	std::sort(names.begin(), names.end());
	return names;
}

void Discover()
{
	const std::string root = AddonManager::Root();
	const std::vector<std::string> off = DisabledIds();

	for (const std::string& name : Folders(root))
	{
		AddonManager::Record record;
		record.folder = root + "\\" + name;

		std::vector<uint8_t> text;

		if (!ReadWholeFile(record.folder + "\\" + kManifestFile, text))
			continue;

		record.manifest = AddonManifest::Parse(std::string(text.begin(), text.end()), name);
		record.preview = FindPreview(record.folder);
		record.enabled = !Contains(off, record.manifest.id);
		g_records.push_back(std::move(record));
	}

	RebuildEnabledFolders();
}

std::string Load(const AddonManager::Record& record, const Uni2AddonHost* host)
{
	if (!record.manifest.Supports(UNI2_GAME_ID_MBTL))
		return "this add-on was made for another game";

	if (!record.manifest.IsNative())
		return "this add-on has no DLL to load";

	std::string path;

	if (!AddonPaths::ResolveContained(record.folder, record.manifest.nativeDll, path))
		return "the DLL path leaves the add-on folder: " + record.manifest.nativeDll;

	const HMODULE module = LoadLibraryA(path.c_str());

	if (module == nullptr)
		return "could not load " + record.manifest.nativeDll + " (error " + std::to_string(GetLastError()) + ")";

	const auto start = reinterpret_cast<Uni2AddonInitFn>(GetProcAddress(module, UNI2_ADDON_INIT_EXPORT));

	if (start == nullptr || !start(host, record.folder.c_str()))
	{
		FreeLibrary(module);
		return start == nullptr ? "the DLL is not an add-on" : "the add-on did not start. The log says why";
	}

	g_plugins.push_back({ module,
		reinterpret_cast<Uni2AddonShutdownFn>(GetProcAddress(module, UNI2_ADDON_SHUTDOWN_EXPORT)) });
	return std::string();
}

}

std::string AddonManager::Root()
{
	return GetModRootPath(kFolder);
}

void AddonManager::Initialize()
{
	if (g_initialized)
		return;

	g_initialized = true;
	CreateDirectoryTree(Root());
	Discover();

	const Uni2AddonHost* const host = AddonHostTable::Build();

	for (Record& record : g_records)
	{
		if (!record.enabled)
			continue;

		record.error = Load(record, host);
		record.loaded = record.error.empty();

		if (record.loaded)
			LOG("AddonManager: loaded %s %s", record.manifest.name.c_str(), record.manifest.version.c_str());
		else
			LOG("AddonManager: failed to load %s: %s", record.manifest.name.c_str(), record.error.c_str());
	}

	LOG("AddonManager: %d of %d add-on(s) loaded", LoadedCount(), static_cast<int>(g_records.size()));
}

void AddonManager::Shutdown()
{
	AddonHostTable::Clear();

	for (const Plugin& plugin : g_plugins)
	{
		if (plugin.shutdown != nullptr)
			plugin.shutdown();

		FreeLibrary(plugin.module);
	}

	g_plugins.clear();
	g_records.clear();
	g_enabledFolders.clear();
	g_initialized = false;
}

const std::vector<AddonManager::Record>& AddonManager::All()
{
	return g_records;
}

const std::vector<std::string>& AddonManager::EnabledFolders()
{
	return g_enabledFolders;
}

const AddonManager::Record* AddonManager::Find(const std::string& id)
{
	for (const Record& record : g_records)
	{
		if (TextList::SameNoCase(record.manifest.id, id))
			return &record;
	}

	return nullptr;
}

int AddonManager::Count()
{
	return static_cast<int>(g_records.size());
}

int AddonManager::LoadedCount()
{
	return static_cast<int>(std::count_if(g_records.begin(), g_records.end(),
		[](const Record& record) { return record.loaded; }));
}

void AddonManager::SetEnabled(size_t index, bool enabled)
{
	if (index >= g_records.size() || g_records[index].enabled == enabled)
		return;

	g_records[index].enabled = enabled;
	g_needsRestart = true;
	SaveDisabledIds();
}

void AddonManager::SetEnabled(const std::string& id, bool enabled)
{
	for (size_t i = 0; i < g_records.size(); ++i)
	{
		if (TextList::SameNoCase(g_records[i].manifest.id, id))
		{
			SetEnabled(i, enabled);
			return;
		}
	}
}

bool AddonManager::NeedsRestart()
{
	return g_needsRestart;
}
