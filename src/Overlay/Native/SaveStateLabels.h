#pragma once

#include <cstddef>

namespace SaveStateLabels
{
	constexpr size_t kBytes = 48;

	void Slot(int slot, bool saved, bool selected, char* out, size_t size);
	void Action(const char* word, int slot, char* out, size_t size);
}
