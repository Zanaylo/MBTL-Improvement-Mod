#include "Training/Dummy/ReversalMap.h"

#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

namespace {

namespace Off = GameOffsets::Reversal;

template <typename T>
T* GlobalAt(ImageSection where, const char* pattern, size_t at)
{
	const uint8_t* const site = BytePattern::FindOnly(where, pattern);
	if (site == nullptr)
		return nullptr;

	const uintptr_t address = ImageScanner::ReadDword(site + at);
	return ImageScanner::InData(address) ? reinterpret_cast<T*>(address) : nullptr;
}

bool IsComplete(const ReversalAddresses& found)
{
	return found.random != nullptr && found.randomState != nullptr && found.pending != nullptr &&
		found.moves != nullptr && found.playback != nullptr && found.playerSide != nullptr &&
		found.commands != nullptr && found.charaSide != 0;
}

}

bool ReversalMap::Resolve(ReversalAddresses& out)
{
	if (!ImageScanner::Initialize())
		return false;

	uint8_t* const roll = BytePattern::FindOnly(ImageScanner::Code(), Off::kRollMove);
	uint8_t* const trigger = BytePattern::FindOnly(ImageScanner::Code(), Off::kTriggerKind);
	if (roll == nullptr || trigger == nullptr)
		return false;

	ReversalAddresses found;
	found.takeAction = ImageScanner::FunctionStart(roll);
	found.findTrigger = ImageScanner::FunctionStart(trigger);
	if (found.takeAction == nullptr || found.findTrigger == nullptr)
		return false;

	const ImageSection action = ImageScanner::Body(found.takeAction);
	found.random = ImageScanner::CallTargetOf(roll + Off::kRollCallAt);
	found.randomState = GlobalAt<void>(action, Off::kRollMove, Off::kRollStateAt);
	found.playback = GlobalAt<int>(action, Off::kRollMove, Off::kRollPlaybackAt);
	found.pending = GlobalAt<uint32_t>(action, Off::kRollMove, Off::kRollPendingAt);
	found.moves = GlobalAt<int>(action, Off::kLoadMoves, Off::kLoadMovesAt);
	found.playerSide = GlobalAt<const int>(action, Off::kLoadPlayerSide, Off::kLoadPlayerSideAt);
	found.commands = GlobalAt<const uintptr_t>(action, Off::kLoadCommands, Off::kLoadCommandsAt);

	if (const uint8_t* const side = BytePattern::FindOnly(action, Off::kLoadCharaSide))
		found.charaSide = ImageScanner::ReadDword(side + Off::kLoadCharaSideAt);

	if (!IsComplete(found))
		return false;

	Anchors::Record("Reversal action", reinterpret_cast<uintptr_t>(found.takeAction), "reversal delay");
	Anchors::Record("Reversal trigger", reinterpret_cast<uintptr_t>(found.findTrigger), "reversal on hit or block");
	Anchors::Record("Reversal moves", reinterpret_cast<uintptr_t>(found.moves), "reversal delay");
	out = found;
	return true;
}
