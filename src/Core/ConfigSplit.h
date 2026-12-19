#pragma once

#include "Core/IniDocument.h"

#include <map>
#include <string>

namespace ConfigSplit
{
	std::map<std::string, std::string> Split(const IniDocument& whole);
}
