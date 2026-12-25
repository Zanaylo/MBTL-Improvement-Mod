#include "Network/SteamClock.h"

#include "Core/X87Precision.h"
#include "Core/logger.h"
#include "Hooks/HookManager.h"

#include <windows.h>

#include <cstdint>

namespace {

using MicrosecondClock_t = int64_t(__cdecl*)();

MicrosecondClock_t oMicrosecondClock = nullptr;
bool g_attempted = false;

// The game leaves x87 at 24 bits. Steam's clock then ran backwards in 48% of the reads after 40 s, and each
// "usecElapsed >= 0" assert froze every thread for 155 ms to write a dump. Raising it for the game would desync.
int64_t __cdecl HookedMicrosecondClock()
{
	const FullX87Precision precision;
	return oMicrosecondClock();
}

}

void SteamClock::Install()
{
	if (g_attempted)
		return;

	const HMODULE steam = GetModuleHandleW(L"tier0_s.dll");
	if (steam == nullptr)
		return;

	g_attempted = true;

	void* const clock = reinterpret_cast<void*>(GetProcAddress(steam, "Plat_USTime"));
	if (clock == nullptr)
	{
		LOG("[SteamClock] this Steam client has no Plat_USTime, its clock is left alone");
		return;
	}

	HookManager::CreateAndEnableHook(clock, &HookedMicrosecondClock, reinterpret_cast<void**>(&oMicrosecondClock),
		"Steam::Plat_USTime");
}
