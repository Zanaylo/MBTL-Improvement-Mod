#pragma once

#include <cstdint>
#include <vector>

struct BgraImage
{
	std::vector<uint8_t> pixels;
	int width = 0;
	int height = 0;
};
