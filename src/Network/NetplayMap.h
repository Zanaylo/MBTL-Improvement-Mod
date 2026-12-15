#pragma once

#include <cstdint>

struct NetplayAddresses
{
	uint8_t* startSession = nullptr;
	uint8_t* backendCtor = nullptr;
	uint8_t* operatorDelete = nullptr;
	uint8_t* serializeState = nullptr;
	uint8_t* saveState = nullptr;

	uintptr_t session = 0;
	uintptr_t savedFrames = 0;
	uintptr_t netplayFrame = 0;
	uintptr_t simFrame = 0;
	uintptr_t soundRollback = 0;
};

namespace NetplayMap
{
	bool Initialize();
	bool IsComplete();
	const NetplayAddresses& Addresses();
}
