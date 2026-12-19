#pragma once

#include <cstdint>

namespace PaletteOrder
{
	enum class Order
	{
		OldestFirst,
		NewestFirst,
		ByName,
		Count
	};

	Order Current();
	void Choose(Order order);

	bool Before(Order order, const char* file, uint64_t created, const char* otherFile, uint64_t otherCreated);
}
