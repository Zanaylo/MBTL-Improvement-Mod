#include "Replay/TakeoverPads.h"

#include "Game/GameOffsets.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"
#include "Training/Dummy/TrainingInputMap.h"

namespace {

namespace Replay = GameOffsets::Replay;

int32_t& SlotOf(int player)
{
	return GameValue<int32_t>(TrainingInputMap::Addresses().inputPadSlots + player * sizeof(int32_t));
}

bool AnyButtonDown(int pad)
{
	const uintptr_t buttons = ReplayMap::Addresses().padButtons + pad * Replay::kPadStride;

	for (int i = 0; i < Replay::kPadButtonCount; ++i)
	{
		if ((GameValue<uint8_t>(buttons + i) & Replay::kPadButtonDown) != 0)
			return true;
	}

	return false;
}

}

int TakeoverPads::Slot(int player)
{
	return SlotOf(player);
}

int TakeoverPads::Pressed()
{
	if (ReplayMap::Addresses().padButtons == 0)
		return kNone;

	for (int pad = 0; pad < Replay::kPadCount; ++pad)
	{
		if (AnyButtonDown(pad))
			return pad;
	}

	return kNone;
}

int TakeoverPads::Choose()
{
	const int pressed = Pressed();

	if (pressed != kNone)
		return pressed;

	if (Slot(0) >= 0)
		return Slot(0);

	return Slot(1) >= 0 ? Slot(1) : 0;
}

bool TakeoverPads::ResetButtonPressed(int pad)
{
	const ReplayAddresses& at = ReplayMap::Addresses();

	if (pad < 0 || pad >= Replay::kPadCount || at.padButtons == 0 || at.padResetButtons == 0)
		return false;

	const int32_t button = GameValue<int32_t>(at.padResetButtons + pad * Replay::kPadBindStride);

	if (button < 0 || button >= Replay::kPadButtonCount)
		return false;

	const uintptr_t state = at.padButtons + pad * Replay::kPadStride + button;
	return (GameValue<uint8_t>(state) & Replay::kPadButtonPressed) != 0;
}

bool TakeoverPads::ResetKeyDown(int pad)
{
	const ReplayAddresses& at = ReplayMap::Addresses();

	if (pad < 0 || pad >= Replay::kKeyBindPads || at.keyResetBinds == 0 || at.keyState == 0)
		return false;

	const uint8_t scanCode = GameValue<uint8_t>(at.keyResetBinds + pad * Replay::kKeyBindStride);

	if (scanCode == 0 || scanCode == Replay::kKeyUnbound)
		return false;

	return (GameValue<uint8_t>(at.keyState + scanCode) & Replay::kKeyDown) != 0;
}

TakeoverPads::Route::Route(int side, int pad)
{
	for (int player = 0; player < 2; ++player)
	{
		m_saved[player] = SlotOf(player);
		SlotOf(player) = player == side ? pad : kNone;
	}
}

TakeoverPads::Route::~Route()
{
	for (int player = 0; player < 2; ++player)
		SlotOf(player) = m_saved[player];
}
