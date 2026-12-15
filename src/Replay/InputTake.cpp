#include "Replay/InputTake.h"

namespace {

constexpr int kLeverShift = 24;
constexpr int kLeverShiftInByte = 4;
constexpr uint32_t kButtons = 0x0F;

bool IsSlot(int slot)
{
	return slot >= 0 && slot < InputTake::kSlots;
}

uint8_t Pack(uint32_t word)
{
	return static_cast<uint8_t>(((word >> kLeverShift) << kLeverShiftInByte) | (word & kButtons));
}

uint32_t Unpack(uint8_t frame)
{
	return (static_cast<uint32_t>(frame >> kLeverShiftInByte) << kLeverShift) | (frame & kButtons);
}

}

void InputTake::Clear()
{
	for (int& length : m_lengths)
		length = 0;

	Rewind();
}

void InputTake::Rewind()
{
	for (int& cursor : m_cursors)
		cursor = 0;
}

bool InputTake::Record(int slot, uint32_t word)
{
	if (!IsSlot(slot) || m_lengths[slot] >= kCapacity)
		return false;

	m_frames[slot][m_lengths[slot]++] = Pack(word);
	return true;
}

uint32_t InputTake::Next(int slot)
{
	if (!IsSlot(slot) || m_cursors[slot] >= m_lengths[slot])
		return 0;

	return Unpack(m_frames[slot][m_cursors[slot]++]);
}

bool InputTake::IsEmpty() const
{
	for (const int length : m_lengths)
	{
		if (length > 0)
			return false;
	}

	return true;
}

int InputTake::Length(int slot) const
{
	return IsSlot(slot) ? m_lengths[slot] : 0;
}
