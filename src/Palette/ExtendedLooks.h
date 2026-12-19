#pragma once

#include "Palette/CharaLook.h"

#include <vector>

namespace ExtendedLooks
{
	std::vector<CharaLook::Look> List(int picked);
	int SlotOf(const std::vector<CharaLook::Look>& looks, const CharaLook::Look& look);

	void Complete(int picked, CharaLook::Look& look);
	bool Exists(int picked, const CharaLook::Look& look);
}
