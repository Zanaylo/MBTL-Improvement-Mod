#pragma once

#include <cstdint>

struct ReplayControlAddresses
{
	uint8_t* prepareBattle = nullptr;
	uint8_t* readPad = nullptr;
	uint8_t* guideText = nullptr;
	uint8_t* drawGuide = nullptr;

	uintptr_t swapConfirm = 0;
	uintptr_t roundOver = 0;
	uintptr_t timeOver = 0;
	uintptr_t guideShown = 0;
};

namespace ReplayControlMap
{
	bool Initialize();
	bool IsComplete();
	const ReplayControlAddresses& Addresses();
}
