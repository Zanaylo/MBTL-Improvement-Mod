#pragma once

#include "Core/KeyBind.h"
#include "Core/PadCombo.h"

namespace Hotkeys
{
	enum Action
	{
		Action_ToggleOverlay,
		Action_ToggleHitbox,
		Action_ToggleFrameMeter,
		Action_FreezeFrame,
		Action_StepForward,
		Action_PreviousPalette,
		Action_NextPalette,
		Action_ToggleDebug,
		Action_RestartGame,
		Action_HideHud,
		Action_HideCharacters,
		Action_SaveState,
		Action_LoadState,
		Action_PrevSaveSlot,
		Action_NextSaveSlot,
		Action_Count,
	};

	const char* Label(Action action);
	const KeyBind& Bind(Action action);
	void SetBind(Action action, const KeyBind& bind);

	bool TakesPad(Action action);
	PadCombo::Buttons Pad(Action action);
	void SetPad(Action action, PadCombo::Buttons combo);
	bool AnyPad();

	const KeyBind& FunctionKey();
	void SetFunctionKey(int virtualKey);

	bool Pressed(Action action);
	bool Repeating(Action action, unsigned delayMs, unsigned intervalMs);

	const char* Describe(Action action);
}
