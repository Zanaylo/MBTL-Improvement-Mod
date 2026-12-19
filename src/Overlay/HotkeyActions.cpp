#include "Overlay/HotkeyActions.h"

#include "Core/Hotkeys.h"
#include "Core/interfaces.h"
#include "Game/GameRestart.h"
#include "Overlay/FrameMeterHud.h"
#include "Overlay/WindowContainer/WindowContainer.h"
#include "Palette/PaletteChoice.h"
#include "Stages/StageCamera.h"
#include "Training/BattleHud.h"
#include "Training/CharacterDraw.h"
#include "Training/FrameStepper.h"
#include "Training/SaveStates/TrainingSaveStates.h"

#include <windows.h>

namespace {

constexpr DWORD kStreamerUnlockMs = 1500;
constexpr int kStreamerUnlockPresses = 4;

int g_streamerPresses = 0;
DWORD g_streamerLastPress = 0;

void RestartGame()
{
	GameRestart::SoftReset();
}

void HandleOverlayToggle(const WindowContainer& windows)
{
	IWindow* const main = windows.GetWindow(WindowType_Main);
	if (main == nullptr)
		return;

	if (g_settings.streamerMode && !main->IsOpen())
	{
		const DWORD now = GetTickCount();
		if (g_streamerPresses == 0 || now - g_streamerLastPress > kStreamerUnlockMs)
			g_streamerPresses = 1;
		else
			++g_streamerPresses;

		g_streamerLastPress = now;
		if (g_streamerPresses < kStreamerUnlockPresses)
			return;

		g_streamerPresses = 0;
	}
	else
	{
		g_streamerPresses = 0;
	}

	main->Toggle();
}

}

void HotkeyActions::Run(const WindowContainer& windows)
{
	if (g_settings.streamerMode && StageCamera::IsActive())
		StageCamera::SetActive(false);

	if (Hotkeys::Pressed(Hotkeys::Action_ToggleOverlay))
		HandleOverlayToggle(windows);

	if (g_settings.streamerMode)
		return;

	if (Hotkeys::Pressed(Hotkeys::Action_ToggleDebug))
		windows.Toggle(WindowType_Debug);

	if (Hotkeys::Pressed(Hotkeys::Action_ToggleHitbox))
		windows.Toggle(WindowType_HitboxOverlay);

	if (Hotkeys::Pressed(Hotkeys::Action_ToggleFrameMeter))
		FrameMeterHud::Toggle();

	if (Hotkeys::Pressed(Hotkeys::Action_FreezeFrame))
		FrameStepper::TogglePaused();

	if (Hotkeys::Pressed(Hotkeys::Action_NextPalette))
		PaletteChoice::Step(PaletteChoice::LocalPlayer(), 1);

	if (Hotkeys::Pressed(Hotkeys::Action_PreviousPalette))
		PaletteChoice::Step(PaletteChoice::LocalPlayer(), -1);

	if (Hotkeys::Pressed(Hotkeys::Action_RestartGame))
		RestartGame();

	if (Hotkeys::Pressed(Hotkeys::Action_HideHud))
		BattleHud::Toggle();

	if (Hotkeys::Pressed(Hotkeys::Action_HideCharacters))
		CharacterDraw::Toggle();

	if (Hotkeys::Pressed(Hotkeys::Action_SaveState))
		TrainingSaveStates::RequestSave();

	if (Hotkeys::Pressed(Hotkeys::Action_LoadState))
		TrainingSaveStates::RequestLoad();

	if (Hotkeys::Pressed(Hotkeys::Action_PrevSaveSlot))
		TrainingSaveStates::StepSlot(-1);

	if (Hotkeys::Pressed(Hotkeys::Action_NextSaveSlot))
		TrainingSaveStates::StepSlot(1);

	const unsigned delay = static_cast<unsigned>(g_settings.stepRepeatDelayMs);
	const unsigned interval = static_cast<unsigned>(g_settings.stepRepeatIntervalMs);

	if (Hotkeys::Repeating(Hotkeys::Action_StepForward, delay, interval))
		FrameStepper::RequestStep(1);

	StageCamera::OnFrame();
}
