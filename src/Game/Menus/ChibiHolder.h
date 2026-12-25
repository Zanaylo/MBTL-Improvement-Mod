#pragma once

#include <cstdint>

namespace ChibiHolder
{
	constexpr int kAvatars = 2;

	struct Avatar
	{
		uintptr_t paletteSlot;
		int chara;
		int colour;
		bool active;
	};

	struct Holder
	{
		int picked;
		Avatar avatars[kAvatars];
	};

	bool Read(uintptr_t address, Holder& out);
}
