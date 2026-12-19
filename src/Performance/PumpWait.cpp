#include "Performance/PumpWait.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/DeviceHooks.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"

#include <intrin.h>
#include <windows.h>

#include <cstring>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace {

constexpr DWORD kMaxSubstitutedMs = 2;
constexpr DWORD kResolveRetryMs = 500;
constexpr DWORD kTimerSlackMs = 20;

using Sleep_t = void(WINAPI*)(DWORD);

Sleep_t oSleep = nullptr;

bool g_installed = false;
volatile LONG g_enabled = 0;
volatile LONG g_skipPostPresent = 0;
volatile LONG g_windowThread = 0;
uintptr_t g_postPresentSleepReturn = 0;
DWORD g_lastResolve = 0;

HANDLE ThreadTimer()
{
	static thread_local HANDLE timer = nullptr;

	if (timer != nullptr)
		return timer;

	timer = CreateWaitableTimerExW(nullptr, nullptr,
		CREATE_WAITABLE_TIMER_MANUAL_RESET | CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
	return timer;
}

DWORD WindowThread()
{
	const DWORD known = static_cast<DWORD>(InterlockedCompareExchange(&g_windowThread, 0, 0));

	if (known != 0)
		return known;

	const DWORD now = GetTickCount();

	if (g_lastResolve != 0 && now - g_lastResolve < kResolveRetryMs)
		return 0;

	g_lastResolve = now;

	const HWND window = DeviceHooks::Window();
	DWORD process = 0;
	const DWORD thread = window != nullptr ? GetWindowThreadProcessId(window, &process) : 0;

	if (thread == 0 || process != GetCurrentProcessId())
		return 0;

	InterlockedExchange(&g_windowThread, static_cast<LONG>(thread));
	LOG("[PumpWait] the game window belongs to thread %lu", static_cast<unsigned long>(thread));
	return thread;
}

bool IsWindowMinimized()
{
	const HWND window = DeviceHooks::Window();
	return window != nullptr && IsIconic(window) != FALSE;
}

uintptr_t VerifyPostPresentSleepReturn()
{
	const uintptr_t base = GetGameBaseAddress();
	if (base == 0)
		return 0;

	const uintptr_t callAddr = base + GameOffsets::Display::kSitePostPresentSleepCall;
	uint8_t bytes[6] = {};
	if (!IsInGameModule(callAddr) || !TryReadMemory(bytes, reinterpret_cast<const void*>(callAddr), sizeof(bytes)))
		return 0;

	if (bytes[0] != 0xFF || bytes[1] != 0x15)
		return 0;

	uint32_t target = 0;
	std::memcpy(&target, bytes + 2, sizeof(target));
	if (target != static_cast<uint32_t>(base + GameOffsets::Display::kSleepImport))
		return 0;

	return base + GameOffsets::Display::kSitePostPresentSleepReturn;
}

bool WaitPrecisely(DWORD milliseconds, bool wakeOnInput)
{
	HANDLE timer = ThreadTimer();

	if (timer == nullptr)
		return false;

	LARGE_INTEGER due = {};
	due.QuadPart = -(static_cast<LONGLONG>(milliseconds) * 10000);

	if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
		return false;

	if (!wakeOnInput)
		return WaitForSingleObject(timer, milliseconds + kTimerSlackMs) != WAIT_FAILED;

	return MsgWaitForMultipleObjectsEx(1, &timer, milliseconds + kTimerSlackMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE) !=
		WAIT_FAILED;
}

void WINAPI HookedSleep(DWORD milliseconds)
{
	const bool pumpEnabled = InterlockedCompareExchange(&g_enabled, 0, 0) != 0;
	const bool skipPostPresent = InterlockedCompareExchange(&g_skipPostPresent, 0, 0) != 0;

	if ((!pumpEnabled && !skipPostPresent) || milliseconds == 0 || milliseconds > kMaxSubstitutedMs)
	{
		oSleep(milliseconds);
		return;
	}

	const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress());

	if (skipPostPresent && g_postPresentSleepReturn != 0 && caller == g_postPresentSleepReturn && !IsWindowMinimized())
		return;

	if (!pumpEnabled)
	{
		oSleep(milliseconds);
		return;
	}

	const bool wakeOnInput = g_settings.pumpWaitAllInput && GetCurrentThreadId() == WindowThread();

	if (!WaitPrecisely(milliseconds, wakeOnInput))
		oSleep(milliseconds);
}

}

bool PumpWait::Install()
{
	if (g_installed)
		return true;

	g_postPresentSleepReturn = VerifyPostPresentSleepReturn();

	if (!HookManager::CreateApiHook(L"kernel32.dll", "Sleep", &HookedSleep, reinterpret_cast<void**>(&oSleep)))
	{
		LOG("[PumpWait] could not hook Sleep");
		return false;
	}

	g_installed = true;
	return true;
}

void PumpWait::Apply()
{
	const bool safe = !Compat::SafeMode();
	const bool wantedPump = g_settings.pumpWait && safe;
	const bool wantedSkip = g_settings.skipPostPresentSleep && safe;

	if (!g_installed && (wantedPump || wantedSkip))
		Install();

	InterlockedExchange(&g_enabled, g_installed && wantedPump ? 1 : 0);
	InterlockedExchange(&g_skipPostPresent, g_installed && wantedSkip && g_postPresentSleepReturn != 0 ? 1 : 0);
}

void PumpWait::Shutdown()
{
	InterlockedExchange(&g_enabled, 0);
	InterlockedExchange(&g_skipPostPresent, 0);
}

bool PumpWait::IsActive()
{
	return InterlockedCompareExchange(&g_enabled, 0, 0) != 0;
}

bool PumpWait::IsSkippingPostPresent()
{
	return InterlockedCompareExchange(&g_skipPostPresent, 0, 0) != 0;
}
