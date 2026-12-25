#pragma once

#include <cstdint>

struct RapidBeatAddresses
{
	uint8_t* loadCommands = nullptr;
	uint8_t* restoreObject = nullptr;
	uintptr_t* currentEnd = nullptr;
};

namespace RapidBeatMap
{
	bool Resolve(RapidBeatAddresses& out);
}
