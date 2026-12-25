#include "Game/MirrorColourRule.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/CodePatch.h"
#include "Hooks/ImageScanner.h"

namespace {

namespace Off = GameOffsets::MirrorColour;

}

uint8_t* MirrorColourRule::Site()
{
	return BytePattern::FindOnly(ImageScanner::Code(), Off::kRule);
}

// In a mirror the game gives P2 colour 1 or 2 when the first of the eight parts of both colours matches, even if the rest
// differs. Each player's texture is separate, so nothing needs the two sides to look different.
void MirrorColourRule::Install()
{
	uint8_t* const site = Site();

	if (site == nullptr)
	{
		LOG("MirrorColourRule: the rule was not found, P2 can still lose the picked colour in a mirror");
		return;
	}

	const bool patched = CodePatch::Write(site, Off::kNothingReplaced, sizeof(Off::kNothingReplaced));

	Anchors::Record("Mirror colour rule", reinterpret_cast<uintptr_t>(site), "P2 keeps the picked colour online");
	LOG("MirrorColourRule: P2 keeps the picked colour in a mirror: %s", patched ? "yes" : "NO");
}
