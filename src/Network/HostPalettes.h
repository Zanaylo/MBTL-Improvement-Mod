#pragma once

#include "Network/RoomPaletteCodec.h"

#include <windows.h>

#include <cstdint>
#include <string>

namespace HostPalettes
{
	void NoteRoom(uint64_t lobby);
	void Publish(uint64_t lobby, const std::string& outfit, DWORD now);
	void Collect(const uint64_t* lobbies, int count);

	unsigned Revision();
	bool Find(uint64_t owner, RoomPaletteCodec::Outfit& out);
}
