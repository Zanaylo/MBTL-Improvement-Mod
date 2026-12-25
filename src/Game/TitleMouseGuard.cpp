#include "Game/TitleMouseGuard.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/CodePatch.h"
#include "Hooks/ImageScanner.h"

namespace {

namespace Off = GameOffsets::TitleMouse;

}

uint8_t* TitleMouseGuard::Site()
{
	return BytePattern::FindOnly(ImageScanner::Code(), Off::kRead);
}

// The title takes a null mouse until DirectInput acquires it once, which fails while the game starts unfocused, and
// then crashes at MBTL.exe+0x3A3AD7. Without the cmove it reads the zeroed mouse state instead.
void TitleMouseGuard::Install()
{
	uint8_t* const site = Site();

	if (site == nullptr)
	{
		LOG("TitleMouseGuard: the title's mouse read was not found, left alone");
		return;
	}

	const bool patched = CodePatch::Write(site + Off::kNullSelectAt, Off::kKeepState, sizeof(Off::kKeepState));

	Anchors::Record("Title mouse", reinterpret_cast<uintptr_t>(site), "starting unfocused no longer crashes the title");
	LOG("TitleMouseGuard: the title accepts a mouse that was never acquired: %s", patched ? "yes" : "NO");
}
