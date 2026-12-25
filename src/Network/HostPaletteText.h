#pragma once

#include <cstdint>
#include <string>

namespace HostPaletteText
{
	std::string Make(uint64_t owner, const std::string& outfit);
	bool Parse(const std::string& text, uint64_t& owner, std::string& outfit);
}
