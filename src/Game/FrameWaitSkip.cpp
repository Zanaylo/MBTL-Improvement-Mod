#include "Game/FrameWaitSkip.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

#include <cstdint>

namespace {

namespace Code = GameOffsets::RoomWatch;

constexpr uint32_t kSkipTheWait = 1;

bool g_searched = false;
uintptr_t g_flag = 0;
bool g_skipped = false;

uintptr_t OperandOf(const char* pattern, size_t at)
{
	const uint8_t* const code = BytePattern::FindOnly(ImageScanner::Code(), pattern);
	return code != nullptr ? ImageScanner::ReadDword(code + at) : 0;
}

uintptr_t FindFlag()
{
	if (!ImageScanner::Initialize())
		return 0;

	const uintptr_t read = OperandOf(Code::kFrameWaitSkipRead, Code::kFrameWaitSkipReadAt);
	const uintptr_t cleared = OperandOf(Code::kFrameWaitSkipClear, Code::kFrameWaitSkipClearAt);

	return read == cleared && ImageScanner::InData(read) ? read : 0;
}

}

bool FrameWaitSkip::IsMeasured()
{
	if (g_searched)
		return g_flag != 0;

	g_searched = true;
	g_flag = FindFlag();
	Anchors::Record("Frame wait skip flag", g_flag, "catch-up");
	LOG("FrameWaitSkip: %s", g_flag != 0 ? "catch-up can run frames without the frame wait"
		: "the frame wait is not the known one, catch-up stays off");
	return g_flag != 0;
}

void FrameWaitSkip::SkipNextWait()
{
	if (IsMeasured())
		g_skipped = TryWrite(g_flag, kSkipTheWait);
}

bool FrameWaitSkip::TakeSkip()
{
	const bool skipped = g_skipped;
	g_skipped = false;
	return skipped;
}
