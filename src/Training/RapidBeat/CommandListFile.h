#pragma once

#include <string>

namespace CommandListFile
{
	bool FromTable(const std::string& table, std::string& outPath, std::string& outName);
}
