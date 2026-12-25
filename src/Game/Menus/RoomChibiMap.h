#pragma once

#include "Game/Menus/ChibiHolder.h"

#include <cstdint>

namespace RoomChibiMap
{
	constexpr int kSlots = 8;

	struct Chibi
	{
		uint64_t steamId;
		ChibiHolder::Holder look;
	};

	bool Initialize();
	uintptr_t Entries();
	uintptr_t Members();

	int LocalSlot();
	bool Read(int slot, Chibi& out);
}
