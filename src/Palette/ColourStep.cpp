#include "Palette/ColourStep.h"

#include <algorithm>

namespace {

int Wrap(int value, int count)
{
	const int remainder = value % count;
	return remainder < 0 ? remainder + count : remainder;
}

}

ColourStep::Result ColourStep::Step(int listCount, Position from, int extendedCount, int delta)
{
	const Result gameMove = { true, from.listIndex, kNoExtended };

	if (listCount <= 0 || extendedCount <= 0 || delta == 0)
		return gameMove;

	const int extended = (std::min)(from.extended, extendedCount);
	const int landing = from.listIndex + delta;

	if (extended == kNoExtended && landing >= 0 && landing < listCount)
		return gameMove;

	const int position = extended == kNoExtended ? from.listIndex : listCount - 1 + extended;
	const int target = Wrap(position + delta, listCount + extendedCount);

	if (target < listCount)
		return { false, target, kNoExtended };

	return { false, kParkIndex, target - listCount + 1 };
}

int ColourStep::LeadIn(int listCount, int target, int delta)
{
	return listCount > 0 ? Wrap(target - (delta < 0 ? -1 : 1), listCount) : 0;
}
