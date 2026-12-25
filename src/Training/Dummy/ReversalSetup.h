#pragma once

#include <string>

struct ReversalEntry
{
	int move = 0;
	int delay = 0;
	bool enabled = true;

	bool IsActive() const;
	bool operator==(const ReversalEntry& other) const;
};

struct ReversalList
{
	static constexpr int kSlots = 5;
	static constexpr int kMaxDelay = 99;

	ReversalEntry entries[kSlots];
};

struct ReversalSetup
{
	int hitDelays[ReversalList::kSlots] = {};
	bool hitEnabled[ReversalList::kSlots] = { true, true, true, true, true };
	ReversalList block;

	bool operator==(const ReversalSetup& other) const;
	bool operator!=(const ReversalSetup& other) const;
	std::string Format() const;
	static ReversalSetup Parse(const std::string& text);
};
