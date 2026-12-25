#pragma once

#include <cstdint>

struct ReversalAddresses
{
	uint8_t* takeAction = nullptr;
	uint8_t* findTrigger = nullptr;
	uint8_t* random = nullptr;
	void* randomState = nullptr;
	uint32_t* pending = nullptr;
	int* moves = nullptr;
	int* playback = nullptr;
	const int* playerSide = nullptr;
	const uintptr_t* commands = nullptr;
	uintptr_t charaSide = 0;
};

namespace ReversalMap
{
	bool Resolve(ReversalAddresses& out);
}
