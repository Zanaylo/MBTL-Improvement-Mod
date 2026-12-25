#include "Palette/MatchColours.h"

#include <algorithm>
#include <iterator>

namespace {

constexpr int kSecondSide = 1;

MatchColours::Recipe EveryPart(int page)
{
	MatchColours::Recipe recipe = {};
	std::fill(std::begin(recipe.parts), std::end(recipe.parts), page);
	return recipe;
}

bool IsEmptyCustom(const MatchColours::Pick& pick)
{
	return pick.colour >= MatchColours::kFirstCustom &&
		std::all_of(std::begin(pick.parts), std::end(pick.parts), [](int page) { return page <= 0; });
}

// 0x2115A0 compares only the first part of both recipes in a mirror, then gives P2 colour 1, or colour 2 when that part is 0.
bool IsMirrorSwap(int firstPart, int secondPart, const MatchColours::Recipe& worn)
{
	return firstPart == secondPart && MatchColours::Same(worn, EveryPart(firstPart == 0 ? 1 : 0));
}

}

MatchColours::Recipe MatchColours::RecipeOf(const Pick& pick)
{
	if (pick.colour < kFirstCustom)
		return EveryPart(pick.colour);

	Recipe recipe = {};
	std::copy(std::begin(pick.parts), std::end(pick.parts), std::begin(recipe.parts));
	return recipe;
}

bool MatchColours::Same(const Recipe& a, const Recipe& b)
{
	return std::equal(std::begin(a.parts), std::end(a.parts), std::begin(b.parts));
}

MatchColours::Verdict MatchColours::Judge(const Pick (&picks)[2], int side, const Recipe& worn)
{
	if (IsEmptyCustom(picks[side]))
		return Verdict::EmptyPick;

	if (Same(RecipeOf(picks[side]), worn))
		return Verdict::AsPicked;

	if (side == kSecondSide && IsMirrorSwap(RecipeOf(picks[0]).parts[0], RecipeOf(picks[1]).parts[0], worn))
		return Verdict::MirrorSwap;

	return Verdict::Changed;
}

const char* MatchColours::TextOf(Verdict verdict)
{
	switch (verdict)
	{
	case Verdict::AsPicked:
		return "as picked";
	case Verdict::EmptyPick:
		return "the pick arrived with no parts, so it shows as colour 1";
	case Verdict::MirrorSwap:
		return "the game replaced it, mirror match with the same first part";
	default:
		return "NOT what was picked";
	}
}
