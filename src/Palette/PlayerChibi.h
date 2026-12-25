#pragma once

#include "Game/Menus/ChibiHolder.h"
#include "Palette/ChibiPaint.h"

#include <cstdint>

namespace PlayerChibi
{
	struct Seat
	{
		ChibiPaint::Chibi chibi;
		uint64_t steamId;
		int draws;
	};

	void Paint(Seat& seat, const ChibiHolder::Holder& holder, uint64_t steamId);
}
