#include "Music/LegacyTracks.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Music/MusicIni.h"
#include "Music/UserMusic.h"

#include <Windows.h>

#include <cstdlib>
#include <string>
#include <vector>

namespace {

constexpr const char* kSection = "Tracks";
constexpr const char* kOldFolder = "Mods\\Bgm\\";
constexpr const char* kExtension = ".ogg";
constexpr char kSeparator = '|';

struct LegacyTrack
{
	std::string file;
	double loopPos;
};

bool Parse(const std::string& value, LegacyTrack& out)
{
	const size_t first = value.find(kSeparator);
	const size_t second = first == std::string::npos ? std::string::npos : value.find(kSeparator, first + 1);

	if (second == std::string::npos || first == 0)
		return false;

	out.file = value.substr(0, first);
	out.loopPos = atof(value.c_str() + second + 1);
	return true;
}

bool Move(const LegacyTrack& track)
{
	const std::string from = GetModRootPath(kOldFolder + track.file + kExtension);
	const std::string to = UserMusic::Root() + "\\" + track.file + kExtension;

	if (GetFileAttributesA(to.c_str()) != INVALID_FILE_ATTRIBUTES)
		return true;

	if (MoveFileA(from.c_str(), to.c_str()) != 0)
		return true;

	LOG("LegacyTracks: %s could not be moved to %s (error %lu)", from.c_str(), to.c_str(), GetLastError());
	return false;
}

}

int LegacyTracks::MoveToUserMusic()
{
	const std::vector<MusicIni::Entry> entries = MusicIni::ReadSection(kSection);

	if (entries.empty())
		return 0;

	CreateDirectoryA(UserMusic::Root().c_str(), nullptr);

	int moved = 0;
	std::vector<MusicIni::Entry> kept;

	for (const MusicIni::Entry& entry : entries)
	{
		LegacyTrack track = {};

		if (!Parse(entry.second, track))
			continue;

		if (!Move(track))
		{
			kept.push_back(entry);
			continue;
		}

		UserMusic::SetLoopPoint(track.file, track.loopPos);
		++moved;
	}

	MusicIni::WriteSection(kSection, kept);
	LOG("LegacyTracks: %d track(s) moved from Mods\\Bgm into Music, %d left behind", moved,
		static_cast<int>(kept.size()));
	return moved;
}
