#include "Replay/ReplayStreams.h"

#include "Game/GameOffsets.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"

#include <algorithm>

namespace {

namespace Replay = GameOffsets::Replay;

struct Entry
{
	uint8_t input;
	uint8_t frames;
};

struct Entries
{
	const Entry* first;
	uint32_t count;
};

Entries EntriesOf(uintptr_t stream)
{
	const uintptr_t begin = GameValue<uint32_t>(stream);
	const uintptr_t end = GameValue<uint32_t>(stream + sizeof(uint32_t));

	return { reinterpret_cast<const Entry*>(begin), static_cast<uint32_t>((end - begin) / sizeof(Entry)) };
}

int FramesIn(const Entries& entries, uint32_t count)
{
	int frames = 0;

	for (uint32_t i = 0; i < count; ++i)
		frames += entries.first[i].frames;

	return frames;
}

// The game's own played-frame counter (+0x0C) is restored from the wrong field when the replay is rewound.
int FramesPlayedIn(uintptr_t stream)
{
	const Entries entries = EntriesOf(stream);
	const uint32_t entry = GameValue<uint32_t>(stream + Replay::kStreamEntry);

	if (entry >= entries.count)
		return FramesIn(entries, entries.count);

	return FramesIn(entries, entry) + GameValue<int>(stream + Replay::kStreamRepeat);
}

template <typename Measure>
int Longest(uint32_t round, Measure measure)
{
	const ReplayStreams::Range streams = ReplayStreams::Of(round);
	int longest = 0;

	for (int i = 0; i < streams.count; ++i)
		longest = (std::max)(longest, measure(streams.first + i * Replay::kStreamStride));

	return longest;
}

}

int ReplayStreams::Rounds()
{
	const ReplayAddresses& at = ReplayMap::Addresses();
	const uint32_t rounds = GameValue<uint32_t>(at.rounds);

	return rounds == 0 ? 0 : static_cast<int>((GameValue<uint32_t>(at.rounds + sizeof(uint32_t)) - rounds) / at.roundStride);
}

int ReplayStreams::CurrentRound()
{
	return GameValue<int>(ReplayMap::Addresses().roundIndex);
}

ReplayStreams::Range ReplayStreams::Of(uint32_t round)
{
	if (round >= static_cast<uint32_t>(Rounds()))
		return {};

	const ReplayAddresses& at = ReplayMap::Addresses();
	const uintptr_t streams = GameValue<uint32_t>(at.rounds) + round * at.roundStride + at.streamsOffset;
	const uintptr_t first = GameValue<uint32_t>(streams);

	return { first, static_cast<int>((GameValue<uint32_t>(streams + sizeof(uint32_t)) - first) / Replay::kStreamStride) };
}

int ReplayStreams::FramesOf(uint32_t round)
{
	return Longest(round, [](uintptr_t stream)
	{
		const Entries entries = EntriesOf(stream);
		return FramesIn(entries, entries.count);
	});
}

int ReplayStreams::FramesPlayed(uint32_t round)
{
	return Longest(round, FramesPlayedIn);
}
