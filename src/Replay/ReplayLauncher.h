#pragma once

#include <cstdint>
#include <vector>

namespace ReplayLauncher
{
	bool Install();

	const char* RefusalReason();
	bool Watch(const std::vector<uint8_t>& file);
}
