#pragma once

#include <cstdint>

namespace GameField
{
	inline uint32_t& At(uintptr_t object, uintptr_t offset)
	{
		return *reinterpret_cast<uint32_t*>(object + offset);
	}
}
