#pragma once

namespace MatchColours
{
	constexpr int kParts = 8;
	constexpr int kSentParts = 6;
	constexpr int kFirstCustom = 42;

	struct Pick
	{
		int chara;
		int colour;
		int parts[kSentParts];
	};

	struct Recipe
	{
		int parts[kParts];
	};

	enum class Verdict
	{
		AsPicked,
		EmptyPick,
		MirrorSwap,
		Changed
	};

	Recipe RecipeOf(const Pick& pick);
	bool Same(const Recipe& a, const Recipe& b);
	Verdict Judge(const Pick (&picks)[2], int side, const Recipe& worn);
	const char* TextOf(Verdict verdict);
}
