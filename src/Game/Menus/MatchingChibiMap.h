#pragma once

#include "Game/Menus/ChibiHolder.h"

#include <cstdint>

namespace MatchingChibiMap
{
	constexpr int kSides = 2;
	constexpr int kNoSide = -1;

	struct Player
	{
		ChibiHolder::Holder look;
		uint64_t steamId;
	};

	struct Screen
	{
		Player players[kSides];
		int localSide;
	};

	bool Initialize();
	uintptr_t Dialog();
	uintptr_t Info();

	bool Read(uintptr_t dialog, uintptr_t info, Screen& out);
}
