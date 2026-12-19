#include "Game/FrameWaitSkip.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"

#include <cstdint>

namespace {

enum class ProbeState
{
	Unchecked,
	Measured,
	Unavailable
};

ProbeState g_state = ProbeState::Unchecked;

bool VerifyFrameWait()
{
	// FrameWait (0x0BE730) checks DAT_00aea610 (RVA 0x6EA610) before the QPC spin loop and zeroes it right after.
	const uintptr_t skipAddr = GetGameBaseAddress() + GameOffsets::RoomWatch::kFrameWaitSkip;
	const uintptr_t fnAddr = GetGameBaseAddress() + GameOffsets::RoomWatch::kFrameWaitFn;
	uint8_t code[0x260] = {};

	if (!TryReadMemory(code, reinterpret_cast<const void*>(fnAddr), sizeof(code)))
		return false;

	const auto target = static_cast<uint32_t>(skipAddr);
	int refs = 0;

	for (size_t i = 0; i + sizeof(target) <= sizeof(code); ++i)
	{
		uint32_t imm = 0;
		memcpy(&imm, code + i, sizeof(imm));
		if (imm == target)
			++refs;
	}

	return refs >= 2;
}

}

bool FrameWaitSkip::IsMeasured()
{
	if (g_state == ProbeState::Unchecked)
		g_state = VerifyFrameWait() ? ProbeState::Measured : ProbeState::Unavailable;

	return g_state == ProbeState::Measured;
}

void FrameWaitSkip::SkipNextWait()
{
	if (!IsMeasured())
		return;

	const uint32_t skip = 1;
	TryWriteMemory(reinterpret_cast<void*>(GetGameBaseAddress() + GameOffsets::RoomWatch::kFrameWaitSkip),
		&skip, sizeof(skip));
}
