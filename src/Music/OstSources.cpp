#include "Music/OstSources.h"

#include "Core/utils.h"
#include "Music/OstPac.h"
#include "Music/OstUniNames.h"
#include "Stages/FbGameFolder.h"
#include "Stages/GameArchive.h"

#include <Windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace {

struct OstSceneEntry
{
	int slot;
	const char* file;
};

struct OstTrackEntry
{
	const char* file;
	const char* title;
	const char* loop;
	const char* loopPos;
};

struct OstTitleEntry
{
	const char* file;
	const char* title;
};

#include "Music/OstDfciScenes.inc"
#include "Music/OstDfciTracks.inc"
#include "Music/OstMbaaScenes.inc"
#include "Music/OstMbaaTracks.inc"
#include "Music/OstUni2Titles.inc"
#include "Music/OstUniScenes.inc"
#include "Music/OstUniTracks.inc"

constexpr const char kOggMagic[] = { 'O', 'g', 'g', 'S' };
constexpr const char* kBgmFolder = "Bgm";
constexpr const char* kTableFile = "bgm.txt";
constexpr const char* kSectionPrefix = "[BGM_";
constexpr size_t kSectionPrefixLength = 5;
constexpr int kMbaaArchives = 10;
constexpr int kLastSceneSlot = 99;

std::string Combine(const std::string& folder, const std::string& name)
{
	std::string out = folder;

	if (!out.empty() && out.back() != '\\')
		out.push_back('\\');

	return out + name;
}

bool Exists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool IsOgg(const std::vector<uint8_t>& audio)
{
	return audio.size() >= sizeof(kOggMagic) && memcmp(audio.data(), kOggMagic, sizeof(kOggMagic)) == 0;
}

void Trim(std::string& text)
{
	const size_t first = text.find_first_not_of(" \t\r\n");

	if (first == std::string::npos)
	{
		text.clear();
		return;
	}

	text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::vector<std::string> Lines(const std::vector<uint8_t>& blob)
{
	std::vector<std::string> out;
	std::string current;

	for (uint8_t byte : blob)
	{
		if (byte == '\n')
		{
			out.push_back(current);
			current.clear();
			continue;
		}

		if (byte != '\r')
			current.push_back(static_cast<char>(byte));
	}

	if (!current.empty())
		out.push_back(current);

	return out;
}

OstSources::Track NewTrack(int sourceSlot)
{
	OstSources::Track track;
	track.loop = "1";
	track.loopPos = "0";
	track.sourceSlot = sourceSlot;
	return track;
}

OstSources::Track FromEntry(const OstTrackEntry& entry)
{
	OstSources::Track track = NewTrack(-1);
	track.file = entry.file;
	track.title = entry.title;
	track.loop = entry.loop;
	track.loopPos = entry.loopPos;
	return track;
}

template <size_t Count>
std::vector<OstSources::Scene> ScenesOf(const OstSceneEntry (&table)[Count])
{
	std::vector<OstSources::Scene> scenes;

	for (const OstSceneEntry& entry : table)
		scenes.push_back({ entry.slot, entry.file });

	return scenes;
}

template <size_t Count>
const char* TitleIn(const OstTrackEntry (&table)[Count], const std::string& file)
{
	for (const OstTrackEntry& entry : table)
	{
		if (_stricmp(entry.file, file.c_str()) == 0)
			return entry.title;
	}

	return nullptr;
}

const char* Uni2Title(const std::string& file)
{
	for (const OstTitleEntry& entry : kUni2Titles)
	{
		if (_stricmp(entry.file, file.c_str()) == 0)
			return entry.title;
	}

	return nullptr;
}

void KeepPlayable(std::vector<OstSources::Track>& tracks)
{
	std::vector<OstSources::Track> kept;

	for (OstSources::Track& track : tracks)
	{
		if (IsOgg(track.audio))
			kept.push_back(std::move(track));
	}

	tracks.swap(kept);
}

std::vector<OstSources::Track> Unique(const std::vector<OstSources::Track>& tracks)
{
	std::vector<OstSources::Track> unique;

	for (const OstSources::Track& track : tracks)
	{
		bool seen = false;

		for (const OstSources::Track& kept : unique)
			seen = seen || _stricmp(kept.file.c_str(), track.file.c_str()) == 0;

		if (!seen)
			unique.push_back(track);
	}

	return unique;
}

std::vector<OstSources::Scene> ScenesFromSlots(const std::vector<OstSources::Track>& tracks)
{
	std::vector<OstSources::Scene> scenes;

	for (const OstSources::Track& track : tracks)
	{
		if (track.sourceSlot > 0 && track.sourceSlot <= kLastSceneSlot)
			scenes.push_back({ track.sourceSlot, track.file });
	}

	return scenes;
}

bool ReadNamed(const std::map<std::string, std::string>& names, const std::string& archive, const std::string& file,
	std::vector<uint8_t>& out)
{
	const auto found = names.find(std::string(kBgmFolder) + "\\" + file + ".ogg");
	return found != names.end() && ReadWholeFile(Combine(archive, found->second), out);
}

std::string UniExecutable(const std::string& folder)
{
	for (const char* name : { "UNIclr.exe", "UNIst.exe" })
	{
		const std::string path = Combine(folder, name);

		if (Exists(path))
			return path;
	}

	return std::string();
}

bool ReadUni(const std::string& folder, OstSources::Album& out, std::string& outError)
{
	const std::string exe = UniExecutable(folder);
	std::map<std::string, std::string> names;

	if (exe.empty() || !OstUniNames::Build(exe, names))
	{
		outError = "the name table in that UNI build could not be read";
		return false;
	}

	const std::string archive = Combine(folder, "d");

	for (const OstTrackEntry& entry : kUniTracks)
	{
		OstSources::Track track = FromEntry(entry);
		ReadNamed(names, archive, track.file, track.audio);
		out.tracks.push_back(std::move(track));
	}

	KeepPlayable(out.tracks);
	out.scenes = ScenesOf(kUniScenes);
	return true;
}

bool ReadUni2(const std::string& folder, OstSources::Album& out, std::string& outError)
{
	std::map<std::string, std::string> names;

	if (!OstUniNames::Build(Combine(folder, "uni2.exe"), names))
	{
		outError = "the name table in that UNI2 build could not be read";
		return false;
	}

	GameArchive archive;
	std::vector<uint8_t> table;

	if (!archive.Open(Combine(folder, "d")) || !archive.Read(kBgmFolder, kTableFile, table))
	{
		outError = "that UNI2 install has no bgm.txt the mod can read";
		return false;
	}

	const std::vector<OstSources::Track> listed = OstSources::ParseTable(table);
	out.scenes = ScenesFromSlots(listed);
	out.tracks = Unique(listed);

	for (OstSources::Track& track : out.tracks)
	{
		const char* const title = Uni2Title(track.file);
		track.title = title != nullptr ? title : track.file;
		ReadNamed(names, Combine(folder, "d"), track.file, track.audio);
	}

	KeepPlayable(out.tracks);
	return true;
}

bool OpenMbaaBgm(const std::string& folder, OstPac::Archive& out)
{
	for (int i = 0; i < kMbaaArchives; ++i)
	{
		char name[16] = {};
		sprintf_s(name, "%04d.p", i);

		OstPac::Archive candidate;

		if (!candidate.Open(Combine(folder, name)))
			continue;

		for (int f = 0; f < candidate.Count(); ++f)
		{
			if (_stricmp(candidate.At(f).folder.c_str(), kBgmFolder) != 0)
				continue;

			out = candidate;
			return true;
		}
	}

	return false;
}

bool ReadPacked(const OstPac::Archive& archive, const std::string& name, std::vector<uint8_t>& out)
{
	for (int i = 0; i < archive.Count(); ++i)
	{
		const OstPac::Entry& entry = archive.At(i);

		if (_stricmp(entry.folder.c_str(), kBgmFolder) == 0 && _stricmp(entry.name.c_str(), name.c_str()) == 0)
			return archive.Read(entry, out);
	}

	return false;
}

bool ReadMbaa(const std::string& folder, OstSources::Album& out, std::string& outError)
{
	OstPac::Archive archive;

	if (!OpenMbaaBgm(folder, archive))
	{
		outError = "no Bgm folder in that game's archives";
		return false;
	}

	std::vector<uint8_t> table;

	if (!ReadPacked(archive, kTableFile, table))
	{
		outError = "that game's bgm.txt could not be read";
		return false;
	}

	out.tracks = Unique(OstSources::ParseTable(table));

	for (OstSources::Track& track : out.tracks)
	{
		const char* const title = TitleIn(kMbaaTracks, track.file);
		track.title = title != nullptr ? title : track.file;
		ReadPacked(archive, track.file + ".ogg", track.audio);
	}

	KeepPlayable(out.tracks);
	out.scenes = ScenesOf(kMbaaScenes);
	return true;
}

bool ReadDfci(const std::string& folder, OstSources::Album& out, std::string& outError)
{
	const std::string bgm = Combine(folder, kBgmFolder);

	for (const OstTrackEntry& entry : kDfciTracks)
	{
		OstSources::Track track = FromEntry(entry);
		ReadWholeFile(Combine(bgm, std::string(entry.file) + ".ogg"), track.audio);
		out.tracks.push_back(std::move(track));
	}

	KeepPlayable(out.tracks);

	if (out.tracks.empty() && Exists(Combine(bgm, "music_themesong.at9")))
	{
		outError = "that is the PS4 version. Its music is ATRAC9, not Ogg. Pick the arcade version instead.";
		return false;
	}

	out.scenes = ScenesOf(kDfciScenes);
	return true;
}

void Describe(OstSources::Game game, OstSources::Album& out)
{
	switch (game)
	{
	case OstSources::Game_UNI2:
		out = { "UNI2", "uni2_", "Under Night In-Birth II Sys:Celes", {}, {} };
		break;
	case OstSources::Game_UNI:
		out = { "UNI", "uni_", "Under Night In-Birth", {}, {} };
		break;
	case OstSources::Game_MBAA:
		out = { "MBAA", "mbaa_", "Melty Blood Actress Again Current Code", {}, {} };
		break;
	case OstSources::Game_DFCI:
		out = { "DFCI", "dfci_", "DENGEKI BUNKO FIGHTING CLIMAX IGNITION", {}, {} };
		break;
	default:
		out = { "", "", "", {}, {} };
		break;
	}
}

}

OstSources::Game OstSources::Detect(const char* folder)
{
	switch (FbGameFolder::Detect(folder))
	{
	case FbGameFolder::Game_UNI2:
		return Game_UNI2;
	case FbGameFolder::Game_UNI:
		return Game_UNI;
	case FbGameFolder::Game_DFCI:
		return Game_DFCI;
	default:
		break;
	}

	const std::string root = folder != nullptr ? folder : "";

	if (!root.empty() && Exists(Combine(root, "MBAA.exe")) && Exists(Combine(root, "0001.p")))
		return Game_MBAA;

	return Game_None;
}

const char* OstSources::Name(Game game)
{
	switch (game)
	{
	case Game_UNI2:
		return "UNDER NIGHT IN-BIRTH II Sys:Celes";
	case Game_UNI:
		return "UNDER NIGHT IN-BIRTH Exe:Late[st] / [cl-r]";
	case Game_MBAA:
		return "MELTY BLOOD Actress Again Current Code";
	case Game_DFCI:
		return "DENGEKI BUNKO FIGHTING CLIMAX IGNITION";
	default:
		return "nothing the mod can take music from";
	}
}

bool OstSources::Read(Game game, const std::string& folder, Album& out, std::string& outError)
{
	Describe(game, out);

	bool read = false;

	switch (game)
	{
	case Game_UNI2:
		read = ReadUni2(folder, out, outError);
		break;
	case Game_UNI:
		read = ReadUni(folder, out, outError);
		break;
	case Game_MBAA:
		read = ReadMbaa(folder, out, outError);
		break;
	case Game_DFCI:
		read = ReadDfci(folder, out, outError);
		break;
	default:
		outError = "that folder is not a French-Bread game the mod knows";
		return false;
	}

	if (read && out.tracks.empty())
	{
		outError = std::string("no track in that ") + out.tag + " install could be read";
		return false;
	}

	return read;
}

std::vector<OstSources::Track> OstSources::ParseTable(const std::vector<uint8_t>& table)
{
	std::vector<Track> tracks;
	Track current = NewTrack(-1);
	bool open = false;

	for (std::string line : Lines(table))
	{
		Trim(line);

		if (line.size() > kSectionPrefixLength && _strnicmp(line.c_str(), kSectionPrefix, kSectionPrefixLength) == 0)
		{
			if (open && !current.file.empty())
				tracks.push_back(current);

			current = NewTrack(atoi(line.c_str() + kSectionPrefixLength));
			open = true;
			continue;
		}

		if (!open)
			continue;

		const size_t comment = line.find("//");

		if (comment != std::string::npos)
		{
			line.erase(comment);
			Trim(line);
		}

		const size_t equals = line.find('=');

		if (equals == std::string::npos)
			continue;

		std::string key = line.substr(0, equals);
		std::string value = line.substr(equals + 1);
		Trim(key);
		Trim(value);

		if (_stricmp(key.c_str(), "File") == 0)
			current.file = value;
		else if (_stricmp(key.c_str(), "IsLoop") == 0)
			current.loop = value;
		else if (_stricmp(key.c_str(), "LoopPos") == 0)
			current.loopPos = value;
	}

	if (open && !current.file.empty())
		tracks.push_back(current);

	return tracks;
}
