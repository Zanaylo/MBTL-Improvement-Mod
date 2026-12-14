#pragma once

#include <cstdint>

struct TrainingInputAddresses
{
	uint8_t* resolvePlayerInput = nullptr;
	uint8_t* startRecording = nullptr;
	uintptr_t inputPadSlots = 0;
	uintptr_t recorder = 0;
	uintptr_t enemyStatus = 0;
	uintptr_t charaInputOffset = 0;
};

namespace TrainingInputMap
{
	bool Initialize();
	const TrainingInputAddresses& Addresses();
}
