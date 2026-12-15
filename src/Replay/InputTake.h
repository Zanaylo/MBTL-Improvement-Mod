#pragma once

#include <cstdint>

class InputTake
{
public:
	static constexpr int kSlots = 4;
	static constexpr int kCapacity = 18000;

	void Clear();
	void Rewind();

	bool Record(int slot, uint32_t word);
	uint32_t Next(int slot);

	bool IsEmpty() const;
	int Length(int slot) const;

private:
	uint8_t m_frames[kSlots][kCapacity] = {};
	int m_lengths[kSlots] = {};
	int m_cursors[kSlots] = {};
};
