#pragma once

#include <cstdint>

namespace InputSendMode
{
	int FlagsFor(uint8_t packetType, bool toOpponent, bool enabled);

	bool Install();
	void OnFrame();
	bool IsInstalled();
	long SentWithoutWaiting();
}
