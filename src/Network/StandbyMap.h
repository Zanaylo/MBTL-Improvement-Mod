#pragma once

#include <cstdint>

struct StandbyAddresses
{
	uint8_t* abort = nullptr;
	uint8_t* restart = nullptr;
	uint8_t* pollStop = nullptr;

	uintptr_t waiting = 0;
	uintptr_t state = 0;
	uintptr_t exitReason = 0;
	uintptr_t matchmaker = 0;
	uintptr_t offlineFlags[2] = {};
};

namespace StandbyMap
{
	bool Find(StandbyAddresses& out);
}
