#pragma once

#include <cstdint>

namespace ColourPreview
{
	void Paint(int side);

	const uint8_t* Colours(int side);
	const char* Title(int side);
}
