#pragma once

#include "Network/NetLink.h"
#include "Network/RoomPaletteCodec.h"

#include <cstdint>
#include <string>

namespace RoomPalettes
{
	constexpr int kMaxMembers = 16;

	void SetLocal(const std::string& text);
	void Tick(const NetLink::Snapshot& snapshot);

	unsigned Revision();
	bool Find(uint64_t member, RoomPaletteCodec::Outfit& out);
}
