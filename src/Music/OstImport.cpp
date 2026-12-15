#include "Music/OstImport.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Music/BgmThemes.h"
#include "Music/MusicRefresh.h"
#include "Music/OstSources.h"

#include <Windows.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {

static_assert(static_cast<int>(OstImport::Source_DFCI) == static_cast<int>(OstSources::Game_DFCI),
	"OstImport::Source mirrors OstSources::Game");

constexpr size_t kNameLimit = 31;
constexpr long kReadDone = 10;
constexpr long kWriteSpan = 85;
constexpr long kAllDone = 100;
constexpr const char* kAuthor = "Raito";

char g_status[256] = "idle";
volatile long g_busy = 0;
volatile long g_finished = 0;
volatile long g_progress = 0;

void SetStatus(const char* text)
{
	strncpy_s(g_status, text, _TRUNCATE);
}

bool WriteText(const std::string& path, const std::string& text)
{
	return WriteWholeFile(path, std::vector<uint8_t>(text.begin(), text.end()));
}

void CreateFolders()
{
	for (const char* folder : { "Mods", "Mods\\Bgm", "library", "Soundpacks" })
		CreateDirectoryA(GetModRootPath(folder).c_str(), nullptr);
}

std::string Lowered(const char* text)
{
	std::string out = text;

	for (char& c : out)
		c = static_cast<char>(tolower(static_cast<unsigned char>(c)));

	return out;
}

std::string PackHeader(const OstSources::Album& album)
{
	return std::string("#pack ") + album.name + "\r\n#tag " + album.tag + "\r\n#author " + kAuthor + "\r\n\r\n";
}

std::string PackLine(const OstSources::Track& track, const std::string& stored)
{
	const std::string& title = track.title.empty() ? stored : track.title;
	return stored + "|" + track.loop + "|" + track.loopPos + "|10000|" + title + "|\r\n";
}

std::string ThemeText(const OstSources::Album& album, const std::set<std::string>& installed)
{
	std::string ini = std::string("[Theme]\r\nName = ") + album.name + "\r\nAuthor = " + kAuthor +
		"\r\nNotes = Imported from your copy\r\n\r\n[Map]\r\n";

	for (const OstSources::Scene& scene : album.scenes)
	{
		if (installed.count(scene.file) == 0)
			continue;

		ini += std::to_string(scene.slot) + " = " + album.prefix + scene.file + "\r\n";
	}

	return ini;
}

bool Install(OstSources::Album& album)
{
	CreateFolders();

	const std::string bgmFolder = GetModRootPath("Mods\\Bgm\\");
	std::string pack = PackHeader(album);
	std::set<std::string> installed;

	for (size_t i = 0; i < album.tracks.size(); ++i)
	{
		OstSources::Track& track = album.tracks[i];
		InterlockedExchange(&g_progress, kReadDone + static_cast<long>(i * kWriteSpan / album.tracks.size()));

		const std::string stored = album.prefix + track.file;

		if (stored.size() > kNameLimit)
		{
			LOG("OstImport: '%s' is too long for the game's 31 character field", stored.c_str());
			continue;
		}

		if (!WriteWholeFile(bgmFolder + stored + ".ogg", track.audio))
			continue;

		std::vector<uint8_t>().swap(track.audio);
		installed.insert(track.file);
		pack += PackLine(track, stored);
	}

	if (installed.empty())
	{
		SetStatus("no track could be written");
		return false;
	}

	WriteText(GetModRootPath("library\\") + Lowered(album.tag) + ".pack", pack);

	const std::string themeFolder = GetModRootPath("Soundpacks\\") + album.tag;
	CreateDirectoryA(themeFolder.c_str(), nullptr);
	WriteText(themeFolder + "\\theme.ini", ThemeText(album, installed));

	sprintf_s(g_status, "%d track(s) from %s installed", static_cast<int>(installed.size()), album.name);
	LOG("OstImport: %s", g_status);
	return true;
}

void Import(const std::string& folder)
{
	const OstSources::Game game = OstSources::Detect(folder.c_str());

	SetStatus("reading the soundtrack...");
	InterlockedExchange(&g_progress, kReadDone / 2);

	OstSources::Album album;
	std::string error;

	if (!OstSources::Read(game, folder, album, error))
	{
		SetStatus(error.c_str());
		LOG("OstImport: %s", g_status);
		return;
	}

	InterlockedExchange(&g_progress, kReadDone);
	Install(album);
}

DWORD WINAPI Worker(void* parameter)
{
	std::string* const folder = static_cast<std::string*>(parameter);

	Import(*folder);
	delete folder;

	InterlockedExchange(&g_progress, kAllDone);
	InterlockedExchange(&g_finished, 1);
	InterlockedExchange(&g_busy, 0);
	return 0;
}

}

OstImport::Source OstImport::Detect(const char* folder)
{
	return static_cast<Source>(OstSources::Detect(folder));
}

const char* OstImport::SourceName(Source source)
{
	return OstSources::Name(static_cast<OstSources::Game>(source));
}

bool OstImport::IsSupported(Source source)
{
	return source != Source_None;
}

bool OstImport::Begin(const char* folder)
{
	if (folder == nullptr || folder[0] == '\0')
		return false;

	if (InterlockedCompareExchange(&g_busy, 1, 0) != 0)
		return false;

	InterlockedExchange(&g_progress, 0);
	SetStatus("looking at that folder...");

	std::string* const copy = new std::string(folder);
	const HANDLE thread = CreateThread(nullptr, 0, &Worker, copy, 0, nullptr);

	if (thread == nullptr)
	{
		delete copy;
		InterlockedExchange(&g_busy, 0);
		SetStatus("could not start the import");
		return false;
	}

	CloseHandle(thread);
	return true;
}

void OstImport::Update()
{
	if (InterlockedCompareExchange(&g_finished, 0, 1) != 1)
		return;

	MusicRefresh::Reindex();
	BgmThemes::Reload();
}

bool OstImport::IsBusy()
{
	return g_busy != 0;
}

int OstImport::Progress()
{
	return static_cast<int>(g_progress);
}

const char* OstImport::StatusText()
{
	return g_status;
}
