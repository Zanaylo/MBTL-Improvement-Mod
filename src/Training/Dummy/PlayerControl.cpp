#include "Training/Dummy/PlayerControl.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Training/BattleMap.h"
#include "Training/Dummy/TrainingInputMap.h"
#include "Training/GameState.h"
#include "Training/Players.h"

#include <windows.h>

namespace {

namespace Battle = GameOffsets::Battle;
namespace Dummy = GameOffsets::Dummy;
namespace InputOff = GameOffsets::Input;

void* g_resolveOriginal = nullptr;
bool g_installed = false;
PlayerControl::LeverFilter g_leverFilter = nullptr;

PlayerControl::Input g_script[2][PlayerControl::kMaxScript] = {};
int g_scriptCount[2] = { 0, 0 };
int g_scriptFrame[2] = { 0, 0 };

bool g_routed = false;
uint32_t g_savedEnemyStatus = 0;
bool g_hasSavedEnemyStatus = false;

volatile LONG g_releasePending = 0;

uint32_t GetEnemyStatus()
{
	const uintptr_t at = TrainingInputMap::Addresses().enemyStatus;
	uint32_t value = 0;
	if (at != 0)
		TryRead(at, value);

	return value;
}

void SetEnemyStatus(uint32_t value)
{
	const uintptr_t at = TrainingInputMap::Addresses().enemyStatus;
	if (at != 0)
		TryWrite(at, value);
}

bool AnythingDriving()
{
	return PlayerControl::IsScriptRunning(0) || PlayerControl::IsScriptRunning(1);
}

void SaveOnce()
{
	if (g_routed)
		return;

	g_savedEnemyStatus = GetEnemyStatus();
	g_hasSavedEnemyStatus = TrainingInputMap::Addresses().enemyStatus != 0;
	g_routed = true;
}

void PutBack()
{
	if (!g_routed)
		return;

	if (g_hasSavedEnemyStatus)
		SetEnemyStatus(g_savedEnemyStatus);

	g_routed = false;
	g_hasSavedEnemyStatus = false;
}

void ReleaseNow()
{
	if (!g_routed && !AnythingDriving())
		return;

	PlayerControl::StopScript(0);
	PlayerControl::StopScript(1);

	PutBack();
}

void FilterLever(uint32_t& word, int player)
{
	if (g_leverFilter == nullptr)
		return;

	const int lever = static_cast<int>(word >> InputOff::kLeverShift);
	const int filtered = g_leverFilter(player, lever);

	if (filtered == lever)
		return;

	const uint32_t buttons = word & ((1u << InputOff::kLeverShift) - 1u);
	word = (static_cast<uint32_t>(filtered) << InputOff::kLeverShift) | buttons;
}

void __cdecl AfterResolvePlayerInput(uint32_t* outWord, int player, int /*facing*/)
{
	if (outWord == nullptr || player < 0 || player > 1 || !GameState::AllowsTrainingTools())
		return;

	FilterLever(*outWord, player);

	if (g_scriptFrame[player] < 0 || g_scriptFrame[player] >= g_scriptCount[player])
		return;

	const PlayerControl::Input frame = g_script[player][g_scriptFrame[player]];
	*outWord = (static_cast<uint32_t>(frame.lever) << InputOff::kLeverShift) |
		(static_cast<uint32_t>(frame.buttons) & 0x0Fu);
}

__declspec(naked) void HookedResolvePlayerInput()
{
	__asm
	{
		push ecx
		push edx
		push dword ptr [esp + 12]
		call g_resolveOriginal
		add esp, 4
		mov eax, dword ptr [esp + 12]
		mov edx, dword ptr [esp]
		mov ecx, dword ptr [esp + 4]
		push eax
		push edx
		push ecx
		call AfterResolvePlayerInput
		add esp, 12
		pop edx
		pop ecx
		ret
	}
}

}

bool PlayerControl::Initialize()
{
	if (g_installed)
		return true;

	uint8_t* const target = TrainingInputMap::Addresses().resolvePlayerInput;
	if (target == nullptr)
		return false;

	if (!HookManager::CreateAndEnableHook(target, reinterpret_cast<void*>(&HookedResolvePlayerInput),
		&g_resolveOriginal, "PlayerControl::ResolvePlayerInput"))
	{
		LOG("PlayerControl: could not hook ResolvePlayerInput");
		return false;
	}

	g_installed = true;
	LOG("PlayerControl: hooked ResolvePlayerInput at 0x%p", target);
	return true;
}

bool PlayerControl::IsAvailable()
{
	return g_installed;
}

int PlayerControl::GetDummySide()
{
	const uintptr_t info = BattleMap::Addresses().battleInfo;
	uint32_t side = 0;
	return info != 0 && TryRead(info + Battle::kPlayerSide, side) && side != 0 ? 0 : 1;
}

void PlayerControl::RunScript(int player, const Input* frames, int count)
{
	if (player < 0 || player > 1)
		return;

	StopScript(player);

	if (frames == nullptr || count <= 0)
		return;

	const int clamped = count < kMaxScript ? count : kMaxScript;
	for (int i = 0; i < clamped; ++i)
		g_script[player][i] = frames[i];

	g_scriptCount[player] = clamped;
	g_scriptFrame[player] = -1;
}

void PlayerControl::StopScript(int player)
{
	if (player < 0 || player > 1)
		return;

	g_scriptCount[player] = 0;
	g_scriptFrame[player] = 0;
}

bool PlayerControl::IsScriptRunning(int player)
{
	if (player < 0 || player > 1)
		return false;

	return g_scriptFrame[player] < g_scriptCount[player];
}

void PlayerControl::SetLeverFilter(LeverFilter filter)
{
	g_leverFilter = filter;
}

void PlayerControl::Update()
{
	if (!GameState::AllowsTrainingTools())
		InterlockedExchange(&g_releasePending, 1);
}

void PlayerControl::OnFrameUpdate()
{
	if (!g_installed)
		return;

	if (InterlockedExchange(&g_releasePending, 0) != 0 || !GameState::AllowsTrainingTools())
	{
		ReleaseNow();
		return;
	}

	if (!AnythingDriving())
	{
		PutBack();
		return;
	}

	for (int player = 0; player < 2; ++player)
	{
		if (IsScriptRunning(player))
			++g_scriptFrame[player];
	}

	SaveOnce();

	const int dummy = GetDummySide();

	if (IsScriptRunning(dummy))
	{
		SetEnemyStatus(Dummy::kEnemyStatusController);
		Players::TakeFromAi(dummy);
	}
}
