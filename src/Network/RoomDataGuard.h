#pragma once

#include "Game/GameOffsets.h"

#include <cstddef>

namespace RoomDataGuard
{
	// FUN_004e2c40 / FUN_006593b0 copy RoomData0 and RoomDataOther0 straight into a 0x3F4-byte stack buffer, and
	// memcpy a third blob sized RoomDataSize0 * 2, all with no bound. Legit rooms stay well under the buffer.
	inline bool IsBlobSafe(long declaredSize, size_t dataLength, size_t dataOtherLength)
	{
		if (declaredSize < 0)
			return false;

		if (static_cast<size_t>(declaredSize) * 2 > GameOffsets::RoomData::kRoomDataBufferBytes)
			return false;

		return dataLength <= GameOffsets::RoomData::kRoomDataBufferBytes &&
			dataOtherLength <= GameOffsets::RoomData::kRoomDataBufferBytes;
	}

	bool Install();
	void OnFrame();
	long Blocked();
}
