#include "Game/Menus/MenuRows.h"

#include <algorithm>

void MenuRows::MoveToEnd(void** items, int count, int row)
{
	if (row < 0 || row >= count)
		return;

	std::rotate(items + row, items + row + 1, items + count);
}

void MenuRows::CloseGap(int* titles, int count, int row)
{
	for (int i = 0; i < count; ++i)
	{
		if (titles[i] > row)
			--titles[i];
	}
}
