#pragma once

#include "Replay/ReplayFile.h"

#include <string>

namespace ReplayFilter
{
	struct Side
	{
		std::string player;
		std::string character;
		int chara = ReplayFile::kNobody;
	};

	struct Wanted
	{
		std::string text;
		int chara = ReplayFile::kNobody;

		bool IsEmpty() const { return text.empty() && chara == ReplayFile::kNobody; }
	};

	bool Matches(const Side (&sides)[ReplayFile::kPlayers], const Wanted& one, const Wanted& other);
}
