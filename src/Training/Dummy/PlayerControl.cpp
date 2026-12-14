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

#include <cstdio>

namespace {

namespace Battle = GameOffsets::Battle;
namespace Chara = GameOffsets::Meter::Chara;
namespace Dummy = GameOffsets::Dummy;
namespace InputOff = GameOffsets::Input;

constexpr int kTapFrames = 4;

void* g_resolveOriginal = nullptr;
bool g_installed = false;

PlayerControl::Mode g_mode = PlayerControl::Mode_Mine;
uint8_t g_heldLever = 0;
uint8_t g_heldButtons = 0;
uint8_t g_tapLever = 0;
uint8_t g_tapButtons = 0;
int g_tapFrames = 0;

PlayerControl::Input g_script[2][PlayerControl::kMaxScript] = {};
int g_scriptCount[2] = { 0, 0 };
int g_scriptFrame[2] = { 0, 0 };

bool g_routed = false;
int32_t g_savedPad[2] = { -1, -1 };
uint32_t g_savedEnemyStatus = 0;
bool g_hasSavedEnemyStatus = false;

volatile LONG g_alive = 0;
volatile LONG g_releasePending = 0;
char g_status[160] = "not driving anything";

int32_t GetPadSlot(int player)
{
	const uintptr_t base = TrainingInputMap::Addresses().inputPadSlots;
	int32_t slot = Dummy::kPadSlotNone;
	if (base != 0 && player >= 0 && player <= 1)
		TryRead(base + static_cast<uintptr_t>(player) * 4, slot);

	return slot;
}

void SetPadSlot(int player, int32_t slot)
{
	const uintptr_t base = TrainingInputMap::Addresses().inputPadSlots;
	if (base != 0 && player >= 0 && player <= 1)
		TryWrite(base + static_cast<uintptr_t>(player) * 4, slot);
}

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

void ClearAiFlag(int player)
{
	const uintptr_t chara = Players::Chara(player);
	if (chara == 0)
		return;

	const uint8_t off = 0;
	TryWrite(chara + Chara::kAiControlled, off);
}

bool AnythingDriving()
{
	return g_mode != PlayerControl::Mode_Mine || g_heldLever != 0 || g_heldButtons != 0 ||
		g_tapFrames > 0 || PlayerControl::IsScriptRunning(0) || PlayerControl::IsScriptRunning(1);
}

void SaveOnce()
{
	if (g_routed)
		return;

	g_savedPad[0] = GetPadSlot(0);
	g_savedPad[1] = GetPadSlot(1);
	g_savedEnemyStatus = GetEnemyStatus();
	g_hasSavedEnemyStatus = TrainingInputMap::Addresses().enemyStatus != 0;
	g_routed = true;
}

void PutBack()
{
	if (!g_routed)
		return;

	SetPadSlot(0, g_savedPad[0]);
	SetPadSlot(1, g_savedPad[1]);

	if (g_hasSavedEnemyStatus)
		SetEnemyStatus(g_savedEnemyStatus);

	g_routed = false;
	g_hasSavedEnemyStatus = false;
}

void ReleaseNow()
{
	if (!g_routed && !AnythingDriving())
		return;

	g_mode = PlayerControl::Mode_Mine;
	g_heldLever = 0;
	g_heldButtons = 0;
	g_tapFrames = 0;

	PlayerControl::StopScript(0);
	PlayerControl::StopScript(1);

	PutBack();
	sprintf_s(g_status, "not driving anything");
}

void __cdecl AfterResolvePlayerInput(uint32_t* outWord, int player, int /*facing*/)
{
	if (outWord == nullptr || player < 0 || player > 1 || !GameState::AllowsTrainingTools())
		return;

	if (g_scriptFrame[player] >= 0 && g_scriptFrame[player] < g_scriptCount[player])
	{
		const PlayerControl::Input frame = g_script[player][g_scriptFrame[player]];
		*outWord = (static_cast<uint32_t>(frame.lever) << InputOff::kLeverShift) |
			(static_cast<uint32_t>(frame.buttons) & 0x0Fu);
		return;
	}

	const int dummy = PlayerControl::GetDummySide();
	if (player == dummy && (g_heldLever != 0 || g_heldButtons != 0 || g_tapFrames > 0))
	{
		uint8_t lever = g_heldLever;
		uint8_t buttons = g_heldButtons;

		if (g_tapFrames > 0)
		{
			if (g_tapLever != 0)
				lever = g_tapLever;

			buttons = static_cast<uint8_t>(buttons | g_tapButtons);
		}

		*outWord = (static_cast<uint32_t>(lever) << InputOff::kLeverShift) |
			(static_cast<uint32_t>(buttons) & 0x0Fu);
	}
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
	{
		sprintf_s(g_status, "input anchor unavailable in this game version");
		return false;
	}

	if (!HookManager::CreateAndEnableHook(target, reinterpret_cast<void*>(&HookedResolvePlayerInput),
		&g_resolveOriginal, "PlayerControl::ResolvePlayerInput"))
	{
		LOG("PlayerControl: could not hook ResolvePlayerInput");
		sprintf_s(g_status, "could not hook input resolver");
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

bool PlayerControl::ReadInput(int player, Input& out)
{
	out.lever = 0;
	out.buttons = 0;

	const uintptr_t inputOffset = TrainingInputMap::Addresses().charaInputOffset;
	if (player < 0 || player > 1 || inputOffset == 0 || !GameState::AllowsTrainingTools())
		return false;

	const uintptr_t chara = Players::Chara(player);
	if (chara == 0)
		return false;

	uint32_t word = 0;
	if (!TryRead(chara + inputOffset, word))
		return false;

	out.lever = static_cast<uint8_t>((word >> InputOff::kLeverShift) & 0xFFu);
	out.buttons = static_cast<uint8_t>(word & 0x0Fu);
	return true;
}

int PlayerControl::GetHomeSide()
{
	const uintptr_t info = BattleMap::Addresses().battleInfo;
	uint32_t side = 0;
	if (info == 0 || !TryRead(info + Battle::kPlayerSide, side))
		return 0;

	return side == 0 ? 0 : 1;
}

int PlayerControl::GetDummySide()
{
	return GetHomeSide() == 0 ? 1 : 0;
}

void PlayerControl::SetMode(Mode mode)
{
	g_mode = mode;
}

PlayerControl::Mode PlayerControl::GetMode()
{
	return g_mode;
}

void PlayerControl::SetHeld(uint8_t lever, uint8_t buttons)
{
	g_heldLever = lever;
	g_heldButtons = buttons;
}

void PlayerControl::Tap(uint8_t lever, uint8_t buttons)
{
	g_tapLever = lever;
	g_tapButtons = buttons;
	g_tapFrames = kTapFrames;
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
	sprintf_s(g_status, "P%d running %d frames", player + 1, clamped);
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

int PlayerControl::GetScriptFrame(int player)
{
	if (player < 0 || player > 1 || g_scriptFrame[player] < 0)
		return 0;

	return g_scriptFrame[player];
}

void PlayerControl::Release()
{
	InterlockedExchange(&g_releasePending, 1);
}

bool PlayerControl::IsDriving()
{
	return g_routed;
}

void PlayerControl::KeepAlive()
{
	InterlockedExchange(&g_alive, 1);
}

void PlayerControl::Update()
{
	const bool alive = InterlockedExchange(&g_alive, 0) != 0;

	if (!GameState::AllowsTrainingTools())
	{
		Release();
		return;
	}

	if (alive || IsScriptRunning(0) || IsScriptRunning(1))
		return;

	if (!g_routed)
		return;

	Release();
}

void PlayerControl::OnFrameUpdate()
{
	if (!g_installed)
		return;

	if (InterlockedExchange(&g_releasePending, 0) != 0)
		ReleaseNow();

	if (!GameState::AllowsTrainingTools())
	{
		ReleaseNow();
		return;
	}

	if (!AnythingDriving())
	{
		if (g_routed)
		{
			PutBack();
			sprintf_s(g_status, "not driving anything");
		}
		return;
	}

	for (int player = 0; player < 2; ++player)
	{
		if (g_scriptFrame[player] >= g_scriptCount[player])
			continue;

		++g_scriptFrame[player];

		if (g_scriptFrame[player] >= g_scriptCount[player])
			sprintf_s(g_status, "P%d script finished", player + 1);
		else
			sprintf_s(g_status, "P%d frame %d of %d", player + 1, g_scriptFrame[player], g_scriptCount[player]);
	}

	if (g_tapFrames > 0)
		--g_tapFrames;

	SaveOnce();

	const int home = GetHomeSide();
	const int away = home == 0 ? 1 : 0;

	if (g_mode != Mode_Mine)
	{
		SetPadSlot(away, g_savedPad[home]);
		SetPadSlot(home, g_mode == Mode_Other ? Dummy::kPadSlotNone : g_savedPad[home]);
	}

	if (g_mode != Mode_Mine || g_heldLever != 0 || g_heldButtons != 0 || g_tapFrames > 0 || IsScriptRunning(away))
	{
		SetEnemyStatus(Dummy::kEnemyStatusController);
		ClearAiFlag(away);
	}
}

const char* PlayerControl::GetStatus()
{
	return g_status;
}
