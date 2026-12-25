#pragma once

#include "Game/Menus/ChibiHolder.h"

#include <cstdint>

namespace SearchChibiMap
{
	constexpr int kRows = 6;

	struct Owner
	{
		uint64_t steamId;
		ChibiHolder::Holder look;
	};

	void Initialize();
	uintptr_t RowDraw();
	uintptr_t PanelDraw();

	int RowSlot(int room, int firstShown);
	bool ReadRow(uintptr_t screen, int room, uintptr_t entry, int& slot, Owner& out);
	bool ReadPanel(uintptr_t panel, uintptr_t look, Owner& out);
}
