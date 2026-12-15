#pragma once

#include "Hooks/ImageScanner.h"

#include <cstdint>
#include <vector>

namespace BytePattern
{
	std::vector<uint8_t*> FindAll(ImageSection where, const char* pattern);
	uint8_t* FindOnly(ImageSection where, const char* pattern);
}
