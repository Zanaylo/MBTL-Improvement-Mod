#pragma once

#include "Palette/CharaLook.h"

namespace ColourPicker
{
	struct Shown
	{
		int chara;
		int extended;
		int count;
		const CharaLook::Look* look;
	};

	bool Install();
	void OnFrame();

	bool Describe(int side, Shown& out);
}
