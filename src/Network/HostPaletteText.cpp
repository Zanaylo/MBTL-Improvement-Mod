#include "Network/HostPaletteText.h"

#include <cerrno>
#include <cstdlib>

namespace {

constexpr char kSeparator = '@';
constexpr int kDecimal = 10;

}

std::string HostPaletteText::Make(uint64_t owner, const std::string& outfit)
{
	if (owner == 0 || outfit.empty())
		return std::string();

	return std::to_string(owner) + kSeparator + outfit;
}

bool HostPaletteText::Parse(const std::string& text, uint64_t& owner, std::string& outfit)
{
	const size_t separator = text.find(kSeparator);

	if (separator == std::string::npos || separator == 0 || separator + 1 == text.size() ||
		text.find_first_not_of("0123456789") != separator)
	{
		return false;
	}

	errno = 0;
	owner = std::strtoull(text.c_str(), nullptr, kDecimal);

	if (owner == 0 || errno == ERANGE)
		return false;

	outfit = text.substr(separator + 1);
	return true;
}
