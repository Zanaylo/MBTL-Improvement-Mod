#include "Network/RoomWatch/RoomPicks.h"

#include "Game/GameOffsets.h"

#include <cstring>

namespace {

namespace Room = GameOffsets::RoomWatch;

bool IsBelow(const uint8_t* field, int32_t limit)
{
	int32_t value = 0;
	std::memcpy(&value, field, sizeof(value));
	return value >= 0 && value < limit;
}

}

bool RoomPicks::AreValid(const uint8_t* picks)
{
	for (size_t at = 0; at < Room::kRoomMatchPicksBytes; at += Room::kRoomPickStride)
	{
		if (!IsBelow(picks + at + Room::kRoomPickChara, Room::kRoomPickCharaLimit) ||
			!IsBelow(picks + at + Room::kRoomPickColour, Room::kRoomPickColourLimit))
		{
			return false;
		}
	}

	return true;
}
