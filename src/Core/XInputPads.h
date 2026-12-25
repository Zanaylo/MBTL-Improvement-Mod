#pragma once

#include "Core/PadCombo.h"

#include <windows.h>

namespace XInputPads
{
	constexpr int kSlots = 4;

	struct Pad
	{
		WORD buttons;
		BYTE leftTrigger;
		BYTE rightTrigger;
		SHORT thumbs[4];
	};

	class PressWatcher
	{
	public:
		bool PollPressed();
		void Forget();
		bool AnyConnected() const;

	private:
		bool SlotPressed(int slot, DWORD tick);

		bool m_live[kSlots] = {};
		DWORD m_retryTick[kSlots] = {};
		DWORD m_packet[kSlots] = {};
		Pad m_previous[kSlots] = {};
		bool m_hasPrevious[kSlots] = {};
	};

	class HeldReader
	{
	public:
		PadCombo::Buttons Read();

	private:
		bool m_live[kSlots] = {};
		DWORD m_retryTick[kSlots] = {};
	};
}
