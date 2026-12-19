#include "Palette/PaletteOrder.h"

#include "Core/interfaces.h"

#include <cstring>

PaletteOrder::Order PaletteOrder::Current()
{
	const int order = g_settings.paletteOrder;
	return order >= 0 && order < static_cast<int>(Order::Count) ? static_cast<Order>(order) : Order::OldestFirst;
}

void PaletteOrder::Choose(Order order)
{
	g_settings.paletteOrder = static_cast<int>(order);
	Settings::SaveInt("Palette", "Order", g_settings.paletteOrder);
}

bool PaletteOrder::Before(Order order, const char* file, uint64_t created, const char* otherFile, uint64_t otherCreated)
{
	if (order == Order::ByName || created == otherCreated)
		return _stricmp(file, otherFile) < 0;

	return order == Order::NewestFirst ? created > otherCreated : created < otherCreated;
}
