#pragma once

#include <cstdint>

struct ReplayAddresses
{
	uint8_t* seekStep = nullptr;
	uint8_t* loadState = nullptr;
	uint8_t* feedInput = nullptr;
	uint8_t* inputStep = nullptr;
	uint8_t* replayKeys = nullptr;
	uint8_t* keyGuide = nullptr;
	uint8_t* matchDecider = nullptr;
	uint8_t* consumeRequest = nullptr;
	uint8_t* pauseMenuInput = nullptr;
	uint8_t* pauseMenuAddItem = nullptr;
	uint8_t* pushMenuItem = nullptr;

	uintptr_t mode = 0;
	uintptr_t seek = 0;
	uintptr_t introState = 0;
	uintptr_t freeze = 0;
	uintptr_t createRound = 0;
	uintptr_t rounds = 0;
	uintptr_t roundIndex = 0;
	uint32_t roundStride = 0;
	uint32_t streamsOffset = 0;
	uintptr_t padButtons = 0;
	uintptr_t padResetButtons = 0;
	uintptr_t keyResetBinds = 0;
	uintptr_t keyState = 0;
};

namespace ReplayMap
{
	bool Initialize();
	bool IsComplete();
	const ReplayAddresses& Addresses();
}
