#include "Replay/ReplayLauncher.h"

#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Replay/ReplayFile.h"
#include "Replay/ReplayListMap.h"
#include "Replay/ReplayMemory.h"
#include "Training/GameState.h"
#include "Training/QuickTraining.h"

#include <windows.h>

namespace {

namespace List = GameOffsets::ReplayList;

using ListStep_t = int(__cdecl*)();
using StopMusic_t = void(__cdecl*)();
using Play_t = void(__fastcall*)(int, const uint8_t*);

constexpr DWORD kGiveUpMs = 15000;

ListStep_t oListStep = nullptr;
std::vector<uint8_t> g_record;
DWORD g_armedAt = 0;
bool g_armed = false;
bool g_ready = false;

uint8_t* ListObject()
{
	return GameValue<uint8_t*>(ReplayListMap::Addresses().list);
}

int& Field(uint8_t* list, size_t offset)
{
	return *reinterpret_cast<int*>(list + offset);
}

bool IsListChoosing()
{
	if (SceneWatch::Current() != List::kSceneList)
		return false;

	uint8_t* const list = ListObject();
	return list != nullptr && Field(list, List::kState) == List::kStateChoosing;
}

bool StillWanted()
{
	if (GetTickCount() - g_armedAt < kGiveUpMs)
		return true;

	g_armed = false;
	LOG("ReplayLauncher: the replay list did not open in time");
	return false;
}

void Play(uint8_t* list)
{
	const ReplayListAddresses& at = ReplayListMap::Addresses();

	reinterpret_cast<StopMusic_t>(at.stopMusic)();
	reinterpret_cast<Play_t>(at.play)(List::kOriginList, g_record.data());

	++GameValue<uint32_t>(at.playCounter);
	GameValue<uint32_t>(at.inputsShown) = GameValue<uint32_t>(at.inputsChosen);
	GameValue<uint32_t>(at.guideShown) = GameValue<uint32_t>(at.guideChosen);

	Field(list, List::kResult) = List::kResultPlays;
	Field(list, List::kState) = List::kStateLeft;
	LOG("ReplayLauncher: the replay was started");
}

int __cdecl HookedListStep()
{
	const int result = oListStep();

	if (!g_armed || result < 0 || !StillWanted())
		return result;

	uint8_t* const list = ListObject();

	if (list == nullptr)
		return result;

	const int state = Field(list, List::kState);

	if (state != List::kStateLoaded && state != List::kStateChoosing)
		return result;

	g_armed = false;
	Play(list);
	return List::kResultPlays;
}

}

bool ReplayLauncher::Install()
{
	if (!ReplayListMap::CanPlay())
		return false;

	g_ready = HookManager::CreateAndEnableHook(ReplayListMap::Addresses().listStep, reinterpret_cast<void*>(&HookedListStep),
		reinterpret_cast<void**>(&oListStep), "replay list step");
	return g_ready;
}

const char* ReplayLauncher::RefusalReason()
{
	if (!g_ready)
		return "Watching files does not work on this game version.";

	if (g_armed)
		return "A replay is already starting.";

	if (GameState::IsBattleRunning() || GameState::IsOnline())
		return "Not while a match is running.";

	if (!IsListChoosing() && !QuickTraining::CanLaunchNow())
		return "Go to the main menu or the game's Replay list first.";

	return nullptr;
}

bool ReplayLauncher::Watch(const std::vector<uint8_t>& file)
{
	if (RefusalReason() != nullptr || !ReplayFile::ToGameRecord(file, g_record))
		return false;

	if (!IsListChoosing() && !QuickTraining::ChooseMenuAction(List::kMenuAction))
		return false;

	g_armedAt = GetTickCount();
	g_armed = true;
	return true;
}
