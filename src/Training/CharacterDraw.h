#pragma once

#include <cstdint>

namespace CharacterDraw
{
	void Install();

	bool IsAvailable();
	const uint8_t* ObjectDrawAddress();
	bool IsHidden();
	void SetHidden(bool hidden);
	void Toggle();

	bool PlayerHidden(int player);
	void SetPlayerHidden(int player, bool hidden);

	bool EffectsHidden();
	void SetEffectsHidden(bool hidden);
	bool EffectsPlayerHidden(int player);
	void SetEffectsPlayerHidden(int player, bool hidden);

	const char* StatusText();
}
