#include "Network/RoomWatch/SeatedPlayers.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"

namespace {

namespace Room = GameOffsets::RoomWatch;

constexpr int32_t kPresent = 0;
constexpr uint8_t kHasId = 1;

}

void SeatedPlayers::Set(const Ids& ids)
{
	m_ids = ids;
}

void SeatedPlayers::Clear()
{
	m_ids = {};
}

void SeatedPlayers::KeepShown(uintptr_t playerInfo) const
{
	for (size_t side = 0; side < m_ids.size(); ++side)
	{
		if (m_ids[side] == 0)
			continue;

		const uintptr_t info = playerInfo + side * Room::kPlayerInfoStride;
		uint64_t shown = 0;

		if (TryRead(info + Room::kPlayerInfoSteamId, shown) && shown == m_ids[side])
			continue;

		TryWrite(info + Room::kPlayerInfoAbsent, kPresent);
		TryWrite(info + Room::kPlayerInfoHasId, kHasId);
		TryWrite(info + Room::kPlayerInfoSteamId, m_ids[side]);
	}
}
