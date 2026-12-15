#pragma once

#include <cstdint>

struct ReplayListAddresses
{
	uint8_t* play = nullptr;
	uint8_t* listStep = nullptr;
	uint8_t* stopMusic = nullptr;
	uint8_t* resultStep = nullptr;

	uintptr_t list = 0;
	uintptr_t playCounter = 0;
	uintptr_t inputsChosen = 0;
	uintptr_t inputsShown = 0;
	uintptr_t guideChosen = 0;
	uintptr_t guideShown = 0;
	uintptr_t autoSave = 0;
};

namespace ReplayListMap
{
	bool Initialize();

	bool CanPlay();
	bool CanAutoSave();

	const ReplayListAddresses& Addresses();
}
