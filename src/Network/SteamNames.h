#pragma once

#include <cstdint>
#include <string>

namespace SteamNames
{
	std::string Resolve(uint64_t steamId);
	int Known();
}
