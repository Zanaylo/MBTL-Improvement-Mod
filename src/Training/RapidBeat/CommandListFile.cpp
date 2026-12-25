#include "Training/RapidBeat/CommandListFile.h"

#include "Game/GameOffsets.h"

#include <algorithm>
#include <cctype>

bool CommandListFile::FromTable(const std::string& table, std::string& outPath, std::string& outName)
{
	const std::string suffix = GameOffsets::RapidBeat::kTableSuffix;
	if (table.size() <= suffix.size() || table.compare(table.size() - suffix.size(), suffix.size(), suffix) != 0)
		return false;

	outName = table.substr(0, table.size() - suffix.size());
	std::transform(outName.begin(), outName.end(), outName.begin(),
		[](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });

	outPath = "./data/" + outName + "/" + outName + "_cmd_0.txt";
	return true;
}
