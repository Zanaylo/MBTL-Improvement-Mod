#include "Core/XInputPads.h"

#include "Game/GameOffsets.h"

namespace {

namespace Input = GameOffsets::Input;

constexpr int kTriggerThreshold = 64;
constexpr int kThumbDeadzone = 12000;
constexpr int kThumbAxes = 4;
constexpr DWORD kDeadSlotRetryMs = 1000;

struct State
{
	DWORD packet;
	XInputPads::Pad pad;
};

using XInputGetState_t = DWORD(WINAPI*)(DWORD, State*);

XInputGetState_t g_getState = nullptr;

XInputGetState_t GetStateFunction()
{
	if (g_getState != nullptr)
		return g_getState;

	const HMODULE module = GetModuleHandleA(Input::kXInputLibrary);
	if (module == nullptr)
		return nullptr;

	g_getState = reinterpret_cast<XInputGetState_t>(
		GetProcAddress(module, MAKEINTRESOURCEA(Input::kXInputGetStateOrdinal)));
	return g_getState;
}

bool CrossedInto(int value, int previous, int threshold)
{
	return value >= threshold && previous < threshold;
}

int Magnitude(SHORT value)
{
	return value < 0 ? -static_cast<int>(value) : value;
}

PadCombo::Buttons HeldOn(const XInputPads::Pad& pad)
{
	PadCombo::Buttons held = pad.buttons;

	if (pad.leftTrigger >= kTriggerThreshold)
		held |= 1u << PadCombo::kLeftTrigger;

	if (pad.rightTrigger >= kTriggerThreshold)
		held |= 1u << PadCombo::kRightTrigger;

	return held;
}

bool Pressed(const XInputPads::Pad& now, const XInputPads::Pad& before)
{
	if ((now.buttons & ~before.buttons) != 0)
		return true;

	if (CrossedInto(now.leftTrigger, before.leftTrigger, kTriggerThreshold) ||
		CrossedInto(now.rightTrigger, before.rightTrigger, kTriggerThreshold))
	{
		return true;
	}

	for (int axis = 0; axis < kThumbAxes; ++axis)
	{
		if (CrossedInto(Magnitude(now.thumbs[axis]), Magnitude(before.thumbs[axis]), kThumbDeadzone))
			return true;
	}

	return false;
}

}

bool XInputPads::PressWatcher::PollPressed()
{
	if (GetStateFunction() == nullptr)
		return false;

	const DWORD tick = GetTickCount();
	bool pressed = false;

	for (int slot = 0; slot < kSlots; ++slot)
		pressed = SlotPressed(slot, tick) || pressed;

	return pressed;
}

void XInputPads::PressWatcher::Forget()
{
	for (bool& previous : m_hasPrevious)
		previous = false;
}

bool XInputPads::PressWatcher::AnyConnected() const
{
	for (bool live : m_live)
	{
		if (live)
			return true;
	}

	return false;
}

bool XInputPads::PressWatcher::SlotPressed(int slot, DWORD tick)
{
	if (!m_live[slot] && tick - m_retryTick[slot] < kDeadSlotRetryMs)
		return false;

	State state = {};

	if (GetStateFunction()(static_cast<DWORD>(slot), &state) != ERROR_SUCCESS)
	{
		m_live[slot] = false;
		m_retryTick[slot] = tick;
		m_hasPrevious[slot] = false;
		return false;
	}

	m_live[slot] = true;

	if (m_hasPrevious[slot] && state.packet == m_packet[slot])
		return false;

	const bool pressed = m_hasPrevious[slot] && Pressed(state.pad, m_previous[slot]);

	m_packet[slot] = state.packet;
	m_previous[slot] = state.pad;
	m_hasPrevious[slot] = true;
	return pressed;
}

PadCombo::Buttons XInputPads::HeldReader::Read()
{
	if (GetStateFunction() == nullptr)
		return 0;

	const DWORD tick = GetTickCount();
	PadCombo::Buttons held = 0;

	for (int slot = 0; slot < kSlots; ++slot)
	{
		if (!m_live[slot] && tick - m_retryTick[slot] < kDeadSlotRetryMs)
			continue;

		State state = {};
		m_live[slot] = GetStateFunction()(static_cast<DWORD>(slot), &state) == ERROR_SUCCESS;

		if (m_live[slot])
			held |= HeldOn(state.pad);
		else
			m_retryTick[slot] = tick;
	}

	return held;
}
