#pragma once

#include <string>

namespace AddonPaths
{
	std::string Resolve(const std::string& folder, const std::string& path);
	bool ResolveContained(const std::string& folder, const std::string& path, std::string& outResolved);
}
