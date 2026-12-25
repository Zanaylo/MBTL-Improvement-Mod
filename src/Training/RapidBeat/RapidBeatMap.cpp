#include "Training/RapidBeat/RapidBeatMap.h"

#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

#include <vector>

namespace {

namespace Off = GameOffsets::RapidBeat;

uint8_t* FindLoadCommands()
{
	const std::vector<uint8_t*> functions =
		ImageScanner::FunctionsReferencing(ImageScanner::FindString(Off::kTableSuffix));

	if (functions.size() != 1 || BytePattern::FindOnly(ImageScanner::Body(functions.front()), Off::kStoreCommandList) == nullptr)
		return nullptr;

	return functions.front();
}

uintptr_t* FindCurrentEnd()
{
	uint8_t* const native = ImageScanner::NativeFunction(Off::kTypeNative);
	if (native == nullptr || BytePattern::FindOnly(ImageScanner::Body(native), Off::kReadType) == nullptr)
		return nullptr;

	const uint8_t* const load = BytePattern::FindOnly(ImageScanner::Body(native), Off::kLoadCurrentEnd);
	const uintptr_t address = load != nullptr ? ImageScanner::ReadDword(load + Off::kLoadCurrentEndAt) : 0;
	return ImageScanner::InData(address) ? reinterpret_cast<uintptr_t*>(address) : nullptr;
}

}

bool RapidBeatMap::Resolve(RapidBeatAddresses& out)
{
	if (!ImageScanner::Initialize())
		return false;

	RapidBeatAddresses found;
	uint8_t* const restore = BytePattern::FindOnly(ImageScanner::Code(), Off::kRestoreType);
	found.restoreObject = restore != nullptr ? ImageScanner::FunctionStart(restore) : nullptr;
	found.loadCommands = FindLoadCommands();
	found.currentEnd = FindCurrentEnd();

	if (found.restoreObject == nullptr || found.loadCommands == nullptr || found.currentEnd == nullptr)
		return false;

	Anchors::Record("Load command list", reinterpret_cast<uintptr_t>(found.loadCommands), "Rapid Beat in the training menu");
	Anchors::Record("Restore battle object", reinterpret_cast<uintptr_t>(found.restoreObject), "Rapid Beat with save states");
	out = found;
	return true;
}
