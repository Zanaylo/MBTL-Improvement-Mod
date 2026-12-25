#include "Training/Dummy/ReversalSetup.h"

#include <algorithm>
#include <sstream>

namespace {

// Lines written by 1.0.0 start with 0 or 1, and only the ones with 1 used their On Block list.
constexpr int kNoBlockList = 0;
constexpr int kFirstWithChecks = 3;
constexpr int kFormat = 3;

int ClampDelay(int delay)
{
	return std::clamp(delay, 0, ReversalList::kMaxDelay);
}

}

bool ReversalEntry::IsActive() const
{
	return enabled && move != 0;
}

bool ReversalEntry::operator==(const ReversalEntry& other) const
{
	return move == other.move && delay == other.delay && enabled == other.enabled;
}

bool ReversalSetup::operator==(const ReversalSetup& other) const
{
	return std::equal(std::begin(hitDelays), std::end(hitDelays), std::begin(other.hitDelays)) &&
		std::equal(std::begin(hitEnabled), std::end(hitEnabled), std::begin(other.hitEnabled)) &&
		std::equal(std::begin(block.entries), std::end(block.entries), std::begin(other.block.entries));
}

bool ReversalSetup::operator!=(const ReversalSetup& other) const
{
	return !(*this == other);
}

std::string ReversalSetup::Format() const
{
	std::ostringstream out;
	out << kFormat;

	for (const int delay : hitDelays)
		out << ' ' << delay;

	for (const bool enabled : hitEnabled)
		out << ' ' << enabled;

	for (const ReversalEntry& entry : block.entries)
		out << ' ' << entry.move << ' ' << entry.delay << ' ' << entry.enabled;

	return out.str();
}

ReversalSetup ReversalSetup::Parse(const std::string& text)
{
	std::istringstream in(text);
	ReversalSetup setup;
	int format = 0;
	in >> format;
	const bool hasChecks = format >= kFirstWithChecks;

	for (int& delay : setup.hitDelays)
	{
		in >> delay;
		delay = ClampDelay(delay);
	}

	if (hasChecks)
	{
		for (bool& enabled : setup.hitEnabled)
			in >> enabled;
	}

	for (ReversalEntry& entry : setup.block.entries)
	{
		in >> entry.move >> entry.delay;
		if (hasChecks)
			in >> entry.enabled;

		entry.move = std::max(entry.move, 0);
		entry.delay = ClampDelay(entry.delay);
	}

	if (in.fail())
		return {};

	if (format == kNoBlockList)
		setup.block = {};

	return setup;
}
