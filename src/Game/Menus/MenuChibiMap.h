#pragma once

#include "Game/Menus/ChibiHolder.h"

#include <cstdint>

namespace MenuChibiMap
{
	constexpr int kMostWidgets = 4;

	bool Initialize();
	int Count();
	uintptr_t Widget(int index);

	bool Read(int index, ChibiHolder::Holder& out);
}
