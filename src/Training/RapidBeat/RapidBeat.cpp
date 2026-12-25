#include "Training/RapidBeat/RapidBeat.h"

#include "Core/logger.h"
#include "Game/GameField.h"
#include "Game/GameOffsets.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Training/BattleMap.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"
#include "Training/Players.h"
#include "Training/RapidBeat/GameCommandLists.h"
#include "Training/RapidBeat/RapidBeatChoice.h"
#include "Training/RapidBeat/RapidBeatMap.h"
#include "Training/RapidBeat/RapidBeatSwitch.h"
#include "Training/TickListener.h"

#include <atomic>

namespace {

namespace Off = GameOffsets::RapidBeat;
namespace Chara = GameOffsets::Meter::Chara;

using RestoreObject_t = int(__fastcall*)(void* object, const uint8_t* buffer);

constexpr int kCharaSlots = GameOffsets::Objects::kCharaSlots;

RapidBeatAddresses g_map;
RestoreObject_t g_restoreOriginal = nullptr;
bool g_installed = false;
bool g_hookEnabled = true;

RapidBeatChoice g_choice;
std::atomic<bool> g_forget{ false };

GameCommandLists g_loader(g_map);
RapidBeatSwitch g_switch(g_loader);

void ForgetLastMatch()
{
	if (g_forget.exchange(false, std::memory_order_acq_rel))
		g_switch.Forget();
}

uintptr_t CharaAt(int slot)
{
	const BattleAddresses& battle = BattleMap::Addresses();
	return battle.charaArray + static_cast<uintptr_t>(slot) * battle.charaStride;
}

bool IsChara(uintptr_t object)
{
	const BattleAddresses& battle = BattleMap::Addresses();
	return object >= battle.charaArray && object < CharaAt(kCharaSlots) &&
		(object - battle.charaArray) % battle.charaStride == 0;
}

void ApplyChoice(uintptr_t chara)
{
	const uint8_t side = *reinterpret_cast<const uint8_t*>(chara + Chara::kSide);
	if (side >= Players::kTeams)
		return;

	const int wanted = g_choice.Wanted(side);
	if (wanted == RapidBeatChoice::kNone || g_switch.Use(chara, wanted))
		return;

	g_choice.Drop(side);
	LOG("RapidBeat: player %d stays as it was, type %d did not load", side + 1, wanted);
}

class Applier : public ITickListener
{
public:
	void OnBattleTick() override
	{
		ForgetLastMatch();
		if (!GameState::IsOfflineTraining())
			return;

		for (int slot = 0; slot < kCharaSlots; ++slot)
		{
			const uintptr_t chara = CharaAt(slot);
			if (GameField::At(chara, Off::kCommandList) == 0)
				continue;

			g_switch.Observe(chara);
			ApplyChoice(chara);
		}

		for (int side = 0; side < Players::kTeams; ++side)
		{
			if (const uintptr_t chara = Players::Chara(side))
				g_choice.NoteLive(side, static_cast<int>(GameField::At(chara, Off::kType)));
		}
	}
};

Applier g_applier;

// A saved state keeps the progress of each command by position, and each type has its own commands.
// The type is restored just before the list, so the list of that type has to be in place here.
int __fastcall HookedRestoreObject(void* object, const uint8_t* buffer)
{
	const uintptr_t chara = reinterpret_cast<uintptr_t>(object);
	if (!GameState::IsOfflineTraining() || !IsChara(chara) || GameField::At(chara, Off::kCommandList) == 0)
		return g_restoreOriginal(object, buffer);

	ForgetLastMatch();
	g_switch.Observe(chara);

	const int read = g_restoreOriginal(object, buffer);
	g_switch.FollowType(chara);
	return read;
}

bool IsMatchOver()
{
	const uint32_t scene = SceneWatch::Current();
	const bool leftBattle = scene != SceneWatch::kNone && scene != static_cast<uint32_t>(GameOffsets::RoomWatch::kSceneBattle);
	return leftBattle || !GameState::IsTraining() || !GameState::IsOnlineKnown() || GameState::IsOnline();
}

void EnableHook(bool enabled)
{
	if (enabled == g_hookEnabled)
		return;

	HookManager::SetHookEnabled(g_map.restoreObject, enabled);
	g_hookEnabled = enabled;
}

}

bool RapidBeat::Install()
{
	if (g_installed)
		return true;

	const BattleAddresses& battle = BattleMap::Addresses();
	if (battle.charaArray == 0 || battle.charaStride == 0 || !RapidBeatMap::Resolve(g_map))
	{
		LOG("RapidBeat: does not work in this game version");
		return false;
	}

	g_installed = HookManager::CreateHook(g_map.restoreObject, reinterpret_cast<void*>(&HookedRestoreObject),
		reinterpret_cast<void**>(&g_restoreOriginal), "RapidBeat::RestoreObject");

	if (g_installed)
		FrameStepper::AddTickListener(&g_applier);

	LOG("RapidBeat: %s", g_installed ? "ready" : "could not hook the state restore");
	return g_installed;
}

void RapidBeat::OnFrame()
{
	if (!g_installed)
		return;

	const bool matchOver = IsMatchOver();
	EnableHook(!matchOver);
	g_choice.OnFrame(matchOver);

	if (!GameState::IsBattleRunning())
		g_forget.store(true, std::memory_order_release);
}

int RapidBeat::Type(int side)
{
	return g_choice.Shown(side);
}

void RapidBeat::Choose(int side, int type)
{
	if (g_installed && GameState::IsOfflineTraining())
		g_choice.Choose(side, type);
}
