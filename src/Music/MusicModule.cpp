#include "Music/MusicModule.h"

#include "D3D9/DeviceHooks.h"
#include "Game/ModFiles.h"
#include "Music/BgmCatalog.h"
#include "Music/BgmControl.h"
#include "Music/BgmLibrary.h"
#include "Music/BgmNames.h"
#include "Music/BgmRules.h"
#include "Music/BgmThemes.h"
#include "Music/BgmVolume.h"
#include "Music/LegacyTracks.h"
#include "Music/MusicAnchors.h"
#include "Music/MusicDebugSection.h"
#include "Music/MusicRefresh.h"
#include "Music/OstImport.h"
#include "Music/SoundpackTransfer.h"
#include "Music/TrackLoader.h"
#include "Music/UserMusic.h"
#include "Music/UserMusicFiles.h"

namespace {

class MusicFrameListener : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override
	{
		OstImport::Update();
		SoundpackTransfer::Update();

		if (UserMusic::ConsumeChanged())
			MusicRefresh::Reindex();

		BgmControl::OnPresent();
	}
};

MusicFrameListener g_listener;
UserMusicFiles g_userMusicFiles;
MusicDebugSection g_debug;

void LoadLibrary()
{
	LegacyTracks::MoveToUserMusic();
	UserMusic::Scan();

	ModFiles::AddSource(&g_userMusicFiles);
	ModFiles::Rescan();

	BgmLibrary::Load();
	BgmNames::Load();
	BgmRules::Load();
	BgmCatalog::Load();
	BgmVolume::Load();
	BgmThemes::Reload();
}

}

void MusicModule::Install()
{
	MusicAnchors::Resolve();
	LoadLibrary();

	DeviceHooks::AddListener(&g_listener);
	DebugSections::Add(&g_debug);

	const MusicAddresses& addresses = MusicAnchors::Get();

	BgmVolume::Install(addresses.setVolume);
	TrackLoader::Install(addresses);
	BgmControl::Install(addresses.play, addresses.stop, addresses.start);
}
