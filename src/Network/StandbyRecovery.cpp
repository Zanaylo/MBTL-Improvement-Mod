#include "Network/StandbyRecovery.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Network/NetLog.h"
#include "Network/StandbyMap.h"
#include "Network/StandbyRecoveryRule.h"

#include <windows.h>

#include <cstdint>

namespace {

namespace Code = GameOffsets::Standby;

using Abort_t = void(__stdcall*)(uint32_t);
using Restart_t = void(__stdcall*)(uint8_t);
using PollStop_t = uint32_t(__cdecl*)();

constexpr uint32_t kLowByte = 0xFF;
constexpr uint8_t kBackToTheQueue = 1;

StandbyAddresses g_at;
Abort_t g_abort = nullptr;
PollStop_t g_pollStop = nullptr;
StandbyRecoveryRule::Tracker g_tracker;
bool g_installed = false;

int32_t ReadState(uintptr_t address)
{
	int32_t value = 0;
	return TryRead(address, value) ? value : 0;
}

bool ReadFlag(uintptr_t address)
{
	uint8_t value = 0;
	return TryRead(address, value) && value != 0;
}

bool IsOffline()
{
	for (const uintptr_t flag : g_at.offlineFlags)
	{
		if (ReadFlag(flag))
			return true;
	}

	return false;
}

StandbyRecoveryRule::Context ReadContext(uint32_t dialogId)
{
	StandbyRecoveryRule::Context context = {};
	context.enabled = g_settings.standbyErrorRecovery;
	context.inTrainingStandby = ReadFlag(g_at.waiting);
	context.standbyState = ReadState(g_at.state);
	context.exitReason = ReadState(g_at.exitReason);
	context.networkOffline = IsOffline();
	context.dialogId = dialogId;
	return context;
}

bool RestartQueue()
{
	if (!TryWrite<int32_t>(g_at.state + Code::kPromptFromState, 0))
		return false;

	reinterpret_cast<Restart_t>(g_at.restart)(kBackToTheQueue);
	return true;
}

bool Recover(StandbyRecoveryRule::Action action)
{
	switch (action)
	{
	case StandbyRecoveryRule::Action::RestartFromActive:
		return RestartQueue();
	case StandbyRecoveryRule::Action::ClearRestartError:
		return TryWrite<int32_t>(g_at.matchmaker + Code::kErrorCategory, 0);
	default:
		return false;
	}
}

void __stdcall DetourAbort(uint32_t dialogId)
{
	const StandbyRecoveryRule::Context context = ReadContext(dialogId);
	const StandbyRecoveryRule::Decision decision = g_tracker.Evaluate(context, GetTickCount64());
	const int32_t category = ReadState(g_at.matchmaker + Code::kErrorCategory);
	const bool recovered = Recover(decision.action);

	NetLog::Write("ranked standby: dialog 0x%x, state %d, exit %d, error category %d: %s (%s, %d of %d retries)", dialogId,
		context.standbyState, context.exitReason, category,
		recovered ? "back to the queue" : "left to the game", StandbyRecoveryRule::RejectReasonName(decision.rejectReason),
		decision.retriesInWindow, StandbyRecoveryRule::kMaxRetriesPerWindow);

	if (!recovered)
		g_abort(dialogId);
}

bool IsReadyToRestart()
{
	return ReadState(g_at.state) == StandbyRecoveryRule::kStateRestarting &&
		ReadState(g_at.matchmaker) == Code::kMatchmakerStopped &&
		ReadState(g_at.matchmaker + Code::kStopStep) == Code::kStopFinished &&
		ReadState(g_at.matchmaker + Code::kErrorCategory) == 0;
}

uint32_t __cdecl DetourPollStop()
{
	if (!ReadFlag(g_at.waiting) || !g_tracker.IsCoolingDown(GetTickCount64()))
	{
		g_tracker.ClearCooldown();
		return g_pollStop();
	}

	if (IsReadyToRestart())
		return 0;

	return g_pollStop() & ~kLowByte;
}

}

bool StandbyRecovery::Install()
{
	if (g_installed)
		return true;

	if (!StandbyMap::Find(g_at))
	{
		LOG("StandbyRecovery: the ranked standby code is not the known one, left alone");
		return false;
	}

	g_installed = HookManager::CreateAndEnableHook(g_at.pollStop, reinterpret_cast<void*>(&DetourPollStop),
			reinterpret_cast<void**>(&g_pollStop), "RankedStandbyStop") &&
		HookManager::CreateAndEnableHook(g_at.abort, reinterpret_cast<void*>(&DetourAbort),
			reinterpret_cast<void**>(&g_abort), "RankedStandbyAbort");

	LOG("StandbyRecovery: %s", g_installed ? "an interrupted search goes back to the queue" : "could not be put in place");
	return g_installed;
}

bool StandbyRecovery::IsInstalled()
{
	return g_installed;
}

void StandbyRecovery::SetEnabled(bool enabled)
{
	g_settings.standbyErrorRecovery = enabled;

	if (!enabled)
		g_tracker.Reset();
}
