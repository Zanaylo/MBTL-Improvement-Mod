#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct OperandPatch
{
	static constexpr size_t kMostBytes = 4;

	uint8_t* at;
	size_t length;
	uint8_t game[kMostBytes];
	uint8_t wanted[kMostBytes];
};

namespace OperandPatches
{
	OperandPatch Dword(uint8_t* at, uint32_t game, uint32_t wanted);
	OperandPatch Byte(uint8_t* at, uint8_t game, uint8_t wanted);

	bool HoldGameBytes(const std::vector<OperandPatch>& patches);
	bool Apply(const std::vector<OperandPatch>& patches);
	bool Restore(const std::vector<OperandPatch>& patches);
}
