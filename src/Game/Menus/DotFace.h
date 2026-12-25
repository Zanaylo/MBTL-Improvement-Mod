#pragma once

#include "Game/Menus/ChibiHolder.h"

#include <cstdint>

namespace DotFace
{
	void Initialize();
	uintptr_t RowDraw();

	bool Read(uintptr_t face, ChibiHolder::Holder& out);
}
