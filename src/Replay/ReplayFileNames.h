#pragma once

#include "Replay/ReplayFile.h"

#include <string>
#include <vector>

namespace ReplayFileNames
{
	constexpr const char* kExtension = ".rep";

	struct Parts
	{
		SYSTEMTIME time = {};
		bool hasTime = false;
		int number = 0;
		std::string players[ReplayFile::kPlayers];
		int charas[ReplayFile::kPlayers] = { ReplayFile::kNobody, ReplayFile::kNobody };
	};

	std::string Stamp(const SYSTEMTIME& time);
	std::string Compose(const ReplayFile::Info& info, const std::string (&players)[ReplayFile::kPlayers], int number);
	Parts Parse(const std::string& file);

	bool HasStamp(const std::vector<std::string>& files, const SYSTEMTIME& time);
	int NextNumber(const std::vector<std::string>& files, const SYSTEMTIME& time);

	std::string NativeName(const SYSTEMTIME& time);
	bool IsNativeName(const std::string& file);
	std::vector<std::string> NativeNewerThan(const std::vector<std::string>& files, const std::string& last);
}
