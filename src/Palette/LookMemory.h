#pragma once

#include "Palette/CharaLook.h"

namespace LookMemory
{
	enum class Slot
	{
		Player1,
		Player2,
		Online,
		Count
	};

	Slot SlotOf(int side, bool online);

	bool Recall(Slot slot, int picked, CharaLook::Look& out);
	void Remember(Slot slot, int picked, const CharaLook::Look& look);
	void Forget(Slot slot, int picked);

	void Confirm(Slot slot, int picked, const CharaLook::Look& look);
	unsigned Confirms(Slot slot);

	void Reload();
}
