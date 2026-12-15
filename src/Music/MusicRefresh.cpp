#include "Music/MusicRefresh.h"

#include "Core/logger.h"

#include "Music/BgmControl.h"
#include "Music/BgmLibrary.h"
#include "Music/BgmRules.h"
#include "Music/BgmThemes.h"
#include "Game/ModFiles.h"
#include "Music/UserMusic.h"

void MusicRefresh::ReloadLibrary()
{
	const std::vector<std::string> before = BgmLibrary::Files();

	BgmLibrary::Load();

	const std::vector<std::string> after = BgmLibrary::Files();

	BgmRules::Remap(before, after);
	BgmControl::Remap(before, after);
}

void MusicRefresh::Reindex()
{
	ModFiles::Rescan();
	ReloadLibrary();
	LOG("MusicRefresh: the music library was reindexed, %d track(s)", BgmLibrary::Count());
}

void MusicRefresh::Rescan()
{
	UserMusic::Scan();
	Reindex();
	BgmThemes::Reload();
}
