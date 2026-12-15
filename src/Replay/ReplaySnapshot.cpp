#include "Replay/ReplaySnapshot.h"

#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"
#include "Replay/ReplayPlayback.h"
#include "Replay/ReplayStreams.h"

#include <algorithm>
#include <cstring>

namespace {

namespace Replay = GameOffsets::Replay;

using LoadState_t = void(__stdcall*)(int, uint8_t*, size_t);

}

void ReplaySnapshot::Take(int frame)
{
	const ReplayAddresses& at = ReplayMap::Addresses();
	const auto* const state = reinterpret_cast<const uint8_t*>(at.seek + Replay::kSeekBuffer);

	m_state.assign(state, state + Replay::kSeekBufferSize);
	m_frame = frame;
	m_round = GameValue<uint32_t>(at.roundIndex);

	const ReplayStreams::Range streams = ReplayStreams::Of(m_round);
	m_streams = (std::min)(streams.count, kMaxStreams);

	for (int i = 0; i < m_streams; ++i)
		m_cursors[i] = GameValue<Cursor>(streams.first + i * Replay::kStreamStride + Replay::kStreamCursor);
}

bool ReplaySnapshot::Load()
{
	if (m_state.empty())
		return false;

	const ReplayAddresses& at = ReplayMap::Addresses();

	if (GameValue<uint32_t>(at.roundIndex) != m_round)
	{
		LOG("ReplaySnapshot: the replay is on round %u, the snapshot belongs to round %u",
			GameValue<uint32_t>(at.roundIndex), m_round);
		return false;
	}

	auto* const state = reinterpret_cast<uint8_t*>(at.seek + Replay::kSeekBuffer);
	std::memcpy(state, m_state.data(), m_state.size());

	uint8_t& snapshotting = GameValue<uint8_t>(at.seek + Replay::kSeekSnapshotting);
	snapshotting = 1;
	reinterpret_cast<LoadState_t>(at.loadState)(0, state, m_state.size());
	snapshotting = 0;

	const ReplayStreams::Range streams = ReplayStreams::Of(m_round);

	for (int i = 0; i < (std::min)(streams.count, m_streams); ++i)
		GameValue<Cursor>(streams.first + i * Replay::kStreamStride + Replay::kStreamCursor) = m_cursors[i];

	GameValue<int>(at.seek + Replay::kSeekFrame) = m_frame;
	ReplayPlayback::StopSeeking();
	return true;
}
