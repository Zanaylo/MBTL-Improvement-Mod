#include "Replay/ReplayFiles.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/DeviceHooks.h"
#include "Network/SteamInterfaces.h"
#include "Network/SteamNames.h"
#include "Replay/ReplayLauncher.h"
#include "Replay/ReplayLibrary.h"
#include "Training/GameState.h"

namespace {

constexpr const char* kSection = "Replays";
constexpr int kFramesBetweenSweeps = 60;
constexpr int kFramesBetweenBatches = 6;

std::string g_status;
int g_countdown = kFramesBetweenSweeps;
int g_inGameList = 0;

ReplayLibrary& Library()
{
	static ReplayLibrary library(GetModRootPath("Replays\\"), &SteamNames::Resolve);
	return library;
}

void FindGameFolder()
{
	if (!Library().GameFolder().empty())
		return;

	const uint32_t account = static_cast<uint32_t>(SteamInterfaces::GetOwnSteamId());

	if (account == 0)
		return;

	Library().SetGameFolder(GetGameDirectory() + "\\Replay\\" + std::to_string(account) + "\\");
	LOG("ReplayFiles: watching the signed-in account's replay folder");
}

void KeepProgress()
{
	if (g_settings.replayLastSaved == Library().LastHandled())
		return;

	g_settings.replayLastSaved = Library().LastHandled();
	Settings::SaveString(kSection, "LastSaved", g_settings.replayLastSaved.c_str());
}

int Sweep()
{
	FindGameFolder();

	const int before = Library().Revision();
	const ReplayLibrary::SweepResult result = Library().Sweep(g_settings.replayAutoExport);
	KeepProgress();

	if (result != ReplayLibrary::SweepResult::Idle)
		g_inGameList = Library().CountInGameList();

	if (Library().Revision() != before)
		g_status = "Last saved: " + Library().Files().front();

	return result == ReplayLibrary::SweepResult::MoreToDo ? kFramesBetweenBatches : kFramesBetweenSweeps;
}

class SweepListener final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override
	{
		if (--g_countdown > 0)
			return;

		g_countdown = GameState::IsBattleRunning() ? kFramesBetweenSweeps : Sweep();
	}
};

SweepListener g_listener;

}

void ReplayFiles::Install()
{
	Library().SetLastHandled(g_settings.replayLastSaved);
	DeviceHooks::AddListener(&g_listener);
}

bool ReplayFiles::SavesEach()
{
	return g_settings.replayAutoExport;
}

void ReplayFiles::SetSavesEach(bool enabled)
{
	g_settings.replayAutoExport = enabled;
	Settings::SaveBool(kSection, "AutoExport", enabled);
}

std::string ReplayFiles::Folder()
{
	return Library().Folder();
}

const std::vector<std::string>& ReplayFiles::List()
{
	return Library().Files();
}

int ReplayFiles::Revision()
{
	return Library().Revision();
}

void ReplayFiles::Refresh()
{
	Library().Refresh();
}

bool ReplayFiles::ReadInfo(const std::string& file, ReplayFile::Info& out)
{
	return Library().ReadInfo(file, out);
}

std::string ReplayFiles::PlayerName(const ReplayFile::Info& info, int side)
{
	return SteamNames::Resolve(info.players[side].steamId);
}

bool ReplayFiles::HasGameFolder()
{
	return !Library().GameFolder().empty();
}

void ReplayFiles::ExportAll()
{
	const int saved = Library().ExportAll();
	g_status = saved == 0 ? "Every replay in the game's list is already in the folder."
		: std::to_string(saved) + " replay(s) exported.";
}

bool ReplayFiles::AddToGameList(const std::string& file, std::string& error)
{
	if (!Library().AddToGameList(file, error))
		return false;

	g_status = "Added to the game's list. Open the Replay screen again to see it.";
	return true;
}

bool ReplayFiles::Watch(const std::string& file, std::string& error)
{
	std::vector<uint8_t> bytes;
	const char* const refusal = ReplayLauncher::RefusalReason();

	if (refusal != nullptr)
		error = refusal;
	else if (!ReadWholeFile(Folder() + file, bytes) || !ReplayLauncher::Watch(bytes))
		error = "That file could not be started.";
	else
		error.clear();

	return error.empty();
}

std::string ReplayFiles::GameListText()
{
	if (!HasGameFolder())
		return "The game's replay folder is not known yet, because Steam did not give the account.";

	return Formatted("%d of %d replays in the game's own list. This folder has no limit.", g_inGameList,
		ReplayLibrary::kGameListCapacity);
}

const std::string& ReplayFiles::StatusText()
{
	return g_status;
}
