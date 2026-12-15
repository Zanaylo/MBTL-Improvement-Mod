#pragma once

#include "D3D9/DeviceListener.h"
#include "Replay/TakeoverSession.h"
#include "Training/TickListener.h"

#include <cstdint>

namespace ReplayTakeover
{
	struct Stats
	{
		uint32_t seekSteps = 0;
		uint32_t inputSteps = 0;
		uint32_t feeds = 0;
		uint32_t playerFrames = 0;
		uint32_t takeFrames = 0;
		uint32_t frozenFrames = 0;
		uint32_t roundOvers = 0;
		uint32_t loads = 0;
		int pad = -1;
		int snapshotFrame = 0;
	};

	bool Install();
	bool IsAvailable();
	bool CanOffer();

	void Request(TakeoverAction action, int side);

	const TakeoverSession& Session();
	const Stats& GetStats();
	const char* StatusText();

	ITickListener* TickListener();
	IDeviceListener* SceneListener();
}
