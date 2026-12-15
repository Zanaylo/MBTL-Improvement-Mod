#pragma once

#include "Replay/ReplayControls.h"

#include "Game/GameOffsets.h"

#include <cstdint>

namespace ReplayPad
{
	ReplayButtons Read();

	class SilencedScope
	{
	public:
		SilencedScope();
		~SilencedScope();

		SilencedScope(const SilencedScope&) = delete;
		SilencedScope& operator=(const SilencedScope&) = delete;

	private:
		uint8_t m_saved[GameOffsets::Replay::kPadCount][GameOffsets::Replay::kPadButtonCount];
	};
}
