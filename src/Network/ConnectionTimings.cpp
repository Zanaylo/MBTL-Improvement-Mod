#include "Network/ConnectionTimings.h"

#include "Core/StateTimer.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Network/NetLog.h"
#include "Network/NetcodeMap.h"

#include <windows.h>

#include <cstdint>

namespace {

StateTimer g_match;
StateTimer g_replayMenu;

void Watch(StateTimer& timer, const char* what, int state)
{
	StateTimer::Change change = {};

	if (timer.Observe(state, GetTickCount(), change))
		NetLog::Write("%s: %d -> %d after %u ms", what, change.from, change.to, change.heldMs);
}

void WatchMatch(uintptr_t address)
{
	int32_t stage = 0;

	if (address != 0 && TryRead(address, stage))
		Watch(g_match, "match connection stage", stage);
}

void WatchReplayMenu(uintptr_t address)
{
	uint32_t menu = 0;
	int32_t state = 0;

	if (address == 0 || !TryRead(address, menu) || menu == 0 ||
		!TryRead(menu + GameOffsets::NetcodeSites::kReplaySaveMenuState, state))
	{
		g_replayMenu.Reset();
		return;
	}

	Watch(g_replayMenu, "replay save menu", state);
}

}

void ConnectionTimings::OnFrame()
{
	if (!NetLog::IsEnabled())
		return;

	WatchMatch(NetcodeMap::Addresses().matchStage);
	WatchReplayMenu(NetcodeMap::Addresses().replaySaveMenu);
}
