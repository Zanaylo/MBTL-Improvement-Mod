#include "Network/InputDelay.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Network/InputDelayRule.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/NetcodeMap.h"

#include <cstdint>

int InputDelay::Frames()
{
	const uintptr_t option = NetcodeMap::Addresses().inputDelay;
	uint8_t frames = 0;

	if (option == 0 || !TryRead(option, frames) || frames > InputDelayRule::kMostFrames)
		return kUnread;

	return frames;
}

bool InputDelay::CanChange()
{
	return !NetLink::InSession();
}

bool InputDelay::SetFrames(int frames)
{
	if (Frames() == kUnread || !InputDelayRule::MayChange(frames, NetLink::InSession()))
		return false;

	if (!TryWrite(NetcodeMap::Addresses().inputDelay, static_cast<uint8_t>(frames)))
		return false;

	LOG("InputDelay: set to %d frame(s)", frames);
	NetLog::Write("input delay: set to %d frame(s) from the overlay", frames);
	return true;
}
