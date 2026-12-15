#include "Replay/ReplayFilter.h"

#include <algorithm>
#include <cctype>

namespace {

bool SameLetter(char one, char other)
{
	return std::tolower(static_cast<unsigned char>(one)) == std::tolower(static_cast<unsigned char>(other));
}

bool Contains(const std::string& text, const std::string& wanted)
{
	return std::search(text.begin(), text.end(), wanted.begin(), wanted.end(), SameLetter) != text.end();
}

bool Fits(const ReplayFilter::Side& side, const ReplayFilter::Wanted& wanted)
{
	if (wanted.chara != ReplayFile::kNobody && side.chara != wanted.chara)
		return false;

	return wanted.text.empty() || Contains(side.player, wanted.text) || Contains(side.character, wanted.text);
}

}

bool ReplayFilter::Matches(const Side (&sides)[ReplayFile::kPlayers], const Wanted& one, const Wanted& other)
{
	return (Fits(sides[0], one) && Fits(sides[1], other)) || (Fits(sides[0], other) && Fits(sides[1], one));
}
