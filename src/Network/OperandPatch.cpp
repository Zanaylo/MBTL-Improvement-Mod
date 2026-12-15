#include "Network/OperandPatch.h"

#include "Core/utils.h"
#include "Hooks/CodePatch.h"

#include <cstring>

namespace {

OperandPatch Make(uint8_t* at, size_t length, const void* game, const void* wanted)
{
	OperandPatch patch = {};
	patch.at = at;
	patch.length = length;
	std::memcpy(patch.game, game, length);
	std::memcpy(patch.wanted, wanted, length);
	return patch;
}

bool Holds(const OperandPatch& patch, const uint8_t* bytes)
{
	uint8_t current[OperandPatch::kMostBytes] = {};

	return patch.at != nullptr && TryReadMemory(current, patch.at, patch.length) &&
		std::memcmp(current, bytes, patch.length) == 0;
}

bool Write(const OperandPatch& patch, const uint8_t* bytes)
{
	return Holds(patch, bytes) || CodePatch::Write(patch.at, bytes, patch.length);
}

}

OperandPatch OperandPatches::Dword(uint8_t* at, uint32_t game, uint32_t wanted)
{
	return Make(at, sizeof(uint32_t), &game, &wanted);
}

OperandPatch OperandPatches::Byte(uint8_t* at, uint8_t game, uint8_t wanted)
{
	return Make(at, sizeof(uint8_t), &game, &wanted);
}

bool OperandPatches::HoldGameBytes(const std::vector<OperandPatch>& patches)
{
	for (const OperandPatch& patch : patches)
	{
		if (!Holds(patch, patch.game))
			return false;
	}

	return !patches.empty();
}

bool OperandPatches::Apply(const std::vector<OperandPatch>& patches)
{
	if (!HoldGameBytes(patches))
		return false;

	for (const OperandPatch& patch : patches)
	{
		if (Write(patch, patch.wanted))
			continue;

		Restore(patches);
		return false;
	}

	return true;
}

bool OperandPatches::Restore(const std::vector<OperandPatch>& patches)
{
	bool restored = !patches.empty();

	for (const OperandPatch& patch : patches)
	{
		if (Holds(patch, patch.wanted))
			restored &= Write(patch, patch.game);
	}

	return restored;
}
