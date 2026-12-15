#pragma once

#include <cstdint>

template <typename T>
T& GameValue(uintptr_t address)
{
	return *reinterpret_cast<T*>(address);
}
