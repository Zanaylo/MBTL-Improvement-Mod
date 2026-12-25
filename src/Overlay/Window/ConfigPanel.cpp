#include "Overlay/Window/ConfigPanel.h"

#include "Core/KeyboardCapture.h"
#include "Core/PadState.h"
#include "Core/Settings.h"
#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/keycodes.h"
#include "Core/logger.h"
#include "Game/ColourSlots.h"
#include "Game/HiddenCharacters.h"
#include "Game/Menus/ButtonPrompts.h"
#include "Game/Menus/ExtendedColours.h"
#include "Game/Menus/TrainingPageOrder.h"
#include "Game/ScreenShake.h"
#include "Overlay/Hud/Toast.h"
#include "Overlay/NotificationBar.h"
#include "Overlay/StageCameraBinds.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/WindowManager.h"
#include "Web/UpdateCheck.h"
#include "Web/UpdateInstall.h"

#include <imgui.h>

#include <windows.h>

namespace {

constexpr int kFunctionRow = Hotkeys::Action_Count;
constexpr const char* kOverlay = "Overlay";
constexpr const char* kTraining = "Training";
constexpr float kSliderWidth = 160.0f;

const char* const kCursorModes[] = { "Automatic", "Drawn by the overlay", "Windows cursor" };
const char* const kButtonPromptModes[] = { "Automatic", "Controller", "Keyboard", "Controller and keyboard" };
static_assert(IM_ARRAYSIZE(kButtonPromptModes) == ButtonPrompts::Mode_Count, "one label per button prompt mode");

bool SaveBoolOnChange(const char* label, bool& value, const char* section, const char* key)
{
	if (!ImGui::Checkbox(label, &value))
		return false;

	Settings::SaveBool(section, key, value);
	return true;
}

}

void ConfigPanel::Draw()
{
	if (!ImGui::BeginTabBar("##config"))
		return;

	if (ImGui::BeginTabItem("General"))
	{
		DrawGeneralTab();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Menus"))
	{
		DrawMenusTab();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Gameplay"))
	{
		DrawGameplayTab();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Keybinds"))
	{
		DrawKeybindsTab();
		ImGui::EndTabItem();
	}
	else
	{
		CancelCapture();
	}

	ImGui::EndTabBar();
}

void ConfigPanel::CancelCapture()
{
	m_capture = -1;
	m_padCapture = -1;
	KeyboardCapture::SetKeyCaptureActive(false);
	StageCameraBinds::CancelCapture();
}

void ConfigPanel::DrawGeneralTab()
{
	ImGui::Text("%s %s", MBTL_IM_NAME, MBTL_IM_VERSION);
	ImGui::Text("%.1f FPS", ImGui::GetIO().Framerate);

	DrawUpdateOptions();
	DrawOverlayOptions();

	UiText::Muted("Changes are saved to MBTL-IM\\Config right away.");
}

void ConfigPanel::DrawMenusTab()
{
	DrawMenuOptions();
	DrawPageOrder();
}

void ConfigPanel::DrawGameplayTab()
{
	DrawScreenShakeOptions();
	DrawStageOptions();
	DrawStepOptions();
	DrawRosterOptions();
}

void ConfigPanel::DrawUpdateOptions()
{
	ImGui::SeparatorText("Updates");

	SaveBoolOnChange("Check for updates on start", g_settings.checkForUpdates, "Mod", "CheckForUpdates");

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Checks GitHub once at startup for a newer version. Nothing downloads until you press "
			"Update now.");

	ImGui::BeginDisabled(UpdateCheck::IsChecking() || UpdateInstall::IsBusy());

	if (ImGui::Button("Check now"))
		UpdateCheck::Refresh();

	ImGui::EndDisabled();

	if (UpdateCheck::HasNewer())
	{
		ImGui::SameLine();

		if (ImGui::Button("Show the update"))
			WindowManager::GetInstance().OpenUpdateNotifier();
	}

	UiText::Muted("%s", UpdateCheck::GetStatusText());
}

void ConfigPanel::DrawOverlayOptions()
{
	ImGui::SeparatorText("Overlay");

	if (ImGui::Checkbox("Streamer mode", &g_settings.streamerMode))
	{
		Settings::SaveBool(kOverlay, "StreamerMode", g_settings.streamerMode);
		if (g_settings.streamerMode)
		{
			NotificationBar::Clear();
			Toast::Clear();
		}
	}

	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Hides all mod and add-on visuals on screen (GekkoNet status, toasts, top bar, "
			"update popups, HUD overlays) and disables custom music, stages, colours, and mod files while "
			"keeping netcode active. Press %s 4 times quickly to open this window while on.",
			KeyBinds::Format(g_settings.toggleOverlayKey).c_str());
	}

	if (g_settings.streamerMode)
	{
		UiText::Muted("Press %s 4 times quickly to open this window while Streamer mode is on.",
			KeyBinds::Format(g_settings.toggleOverlayKey).c_str());
	}

	if (g_settings.streamerMode != Settings::IsStreamerModeFrozen())
	{
		UiText::Warn("Restart the game to finish hiding or restoring in-game menu tabs, custom music, stages, "
			"colours, and mods.");
	}

	SaveBoolOnChange("Keep hitboxes visible when the game is paused", g_settings.drawWhilePaused, kOverlay,
		"DrawWhileGamePaused");
	SaveBoolOnChange("Show notifications", g_settings.notifications, kOverlay, "Notifications");

	Ui::SetItemWidth(kSliderWidth);
	ImGui::SliderFloat("Interface scale", &g_settings.uiScale, 0.5f, 3.0f, "%.2fx");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveFloat(kOverlay, "UiScale", g_settings.uiScale);

	Ui::SetItemWidth(kSliderWidth);
	ImGui::SliderFloat("Text size", &g_settings.fontSize, 10.0f, 32.0f, "%.0f px");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveFloat(kOverlay, "FontSize", g_settings.fontSize);

	Ui::SetItemWidth(kSliderWidth);

	if (ImGui::Combo("Mouse cursor", &g_settings.overlayCursor, kCursorModes, IM_ARRAYSIZE(kCursorModes)))
		Settings::SaveInt(kOverlay, "Cursor", g_settings.overlayCursor);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Automatic: uses the Windows cursor when kept visible, or draws the overlay's own cursor "
			"in fullscreen and under graphics wrappers.");

	SaveBoolOnChange("Keep the Windows cursor visible", g_settings.keepWindowsPointer, kOverlay, "KeepWindowsPointer");

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Stops the game from hiding the Windows mouse cursor in fullscreen. Takes effect on restart.");
}

void ConfigPanel::DrawMenuOptions()
{
	ImGui::SeparatorText("Training menu");

	SaveBoolOnChange("Horizontal training pause menu (UNI2 layout)", g_settings.horizontalMainMenu, "Menu",
		"HorizontalMainMenu");

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Uses UNI2's horizontal paged Training Menu layout styled in MBTL's blue theme, "
			"including Improvement Mod and Save States pages. Turn off to restore MBTL's vertical sidebar.");

	Ui::SetItemWidth(kSliderWidth);

	if (ImGui::Combo("Button icons", &g_settings.buttonPrompts, kButtonPromptModes, IM_ARRAYSIZE(kButtonPromptModes)))
		Settings::SaveInt("Menu", "ButtonPrompts", g_settings.buttonPrompts);

	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Which buttons the game's menus show. Automatic follows the device you used last, "
			"keyboard keys come from the game's Keyboard Settings (Menu).");
	}
}

void ConfigPanel::DrawPageOrder()
{
	ImGui::SeparatorText("Training menu pages");

	TrainingPageOrder::Page pages[TrainingPageOrder::kMaxPages] = {};
	const int count = TrainingPageOrder::Copy(pages, TrainingPageOrder::kMaxPages);

	if (count == 0)
	{
		ImGui::TextDisabled("The pages are listed here after the training menu is opened for the first time.");
		return;
	}

	for (int i = 0; i < count; ++i)
	{
		ImGui::PushID(i);

		ImGui::BeginDisabled(i == 0);
		if (ImGui::ArrowButton("##up", ImGuiDir_Up))
			TrainingPageOrder::Move(i, i - 1);
		ImGui::EndDisabled();

		ImGui::SameLine();
		ImGui::BeginDisabled(i == count - 1);
		if (ImGui::ArrowButton("##down", ImGuiDir_Down))
			TrainingPageOrder::Move(i, i + 1);
		ImGui::EndDisabled();

		ImGui::SameLine();
		ImGui::Text("%d. %s", i + 1, pages[i].name);
		ImGui::PopID();
	}

	if (ImGui::Button("Restore the game's order"))
		TrainingPageOrder::Reset();
}

void ConfigPanel::DrawScreenShakeOptions()
{
	ImGui::SeparatorText("Screen shake");

	int shake = ScreenShake::GetIntensity();

	ImGui::BeginDisabled(!ScreenShake::IsAvailable());
	Ui::SetItemWidth(kSliderWidth);

	if (ImGui::SliderInt("Screen shake strength", &shake, 0, ScreenShake::kFullPercent, "%d%%"))
		ScreenShake::SetIntensity(shake);

	if (ImGui::IsItemDeactivatedAfterEdit())
	{
		g_settings.screenShake = ScreenShake::GetIntensity();
		Settings::SaveInt("Video", "ScreenShake", g_settings.screenShake);
	}

	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Scales every screen shake in the game (heavy hits, supers, cutscenes). Shakes keep their "
			"length and timing and only move less. 100%% is the game's default and 0 turns shaking off.");
	}

	ImGui::EndDisabled();

	if (!ScreenShake::IsAvailable())
		UiText::Warn("%s", ScreenShake::StatusText());
}

void ConfigPanel::DrawStageOptions()
{
	ImGui::SeparatorText("Stages");

	if (ImGui::Checkbox("Advanced stage options", &g_settings.advancedStages))
		Settings::SaveBool("Stages", "AdvancedOptions", g_settings.advancedStages);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Shows \"Stage position and camera\" in the Stages window during a match.");
}

void ConfigPanel::DrawStepOptions()
{
	ImGui::SeparatorText("Holding the next frame key");

	Ui::SetItemWidth(kSliderWidth);
	ImGui::SliderInt("Wait before repeating", &g_settings.stepRepeatDelayMs, 0, 1000, "%d ms");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveInt(kTraining, "StepRepeatDelayMs", g_settings.stepRepeatDelayMs);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("How long to hold the key before it keeps stepping. A tap always moves one frame.");

	Ui::SetItemWidth(kSliderWidth);
	ImGui::SliderInt("Between steps", &g_settings.stepRepeatIntervalMs, 16, 500, "%d ms");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveInt(kTraining, "StepRepeatIntervalMs", g_settings.stepRepeatIntervalMs);
}

void ConfigPanel::DrawRosterOptions()
{
	ImGui::SeparatorText("Characters");

	SaveBoolOnChange("Unlock hidden characters", g_settings.unlockHiddenCharacters, "Roster", "UnlockHiddenCharacters");

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Lets you pick locked characters, such as Mario's Sister, on character select and in "
			"training's quick character select. Offline only: it turns off in online modes. They were not made "
			"for normal play, so expect glitches.");

	if (!HiddenCharacters::IsAvailable())
	{
		UiText::Warn("%s", HiddenCharacters::StatusText());
		return;
	}

	if (g_settings.unlockHiddenCharacters)
		UiText::Muted("%s", HiddenCharacters::StatusText());

	DrawColourSlotOptions();
}

void ConfigPanel::DrawExtendedColourOptions()
{
	ImGui::BeginDisabled(!ExtendedColours::IsAvailable());
	SaveBoolOnChange("EX colours in character select", g_settings.paletteExtendedSlots, "Palette", "ExtendedSlots");
	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("%s", "Your saved palettes come after the game's last colour as EX01, EX02 and so on, in the "
			"order of the palette library. The match starts with the colour you pick. Online, players without the "
			"mod see Color 1.");

	if (!ExtendedColours::IsAvailable())
		UiText::Warn("%s", "EX colours are not supported on this game version.");
}

void ConfigPanel::DrawColourSlotOptions()
{
	ImGui::SeparatorText("Colours");

	DrawExtendedColourOptions();
	SaveBoolOnChange("Unlock unused colour slots", g_settings.unlockColourSlots, "Roster", "UnlockColourSlots");

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Character select offers all 42 colour slots the game can address instead of the usual "
			"stock ones. MBTL only ships artwork for the stock colours, so the extra slots repeat colour 1 until a "
			"palette mod fills those pages. Made for palette makers, not for new colours on its own.");

	if (!ColourSlots::IsAvailable())
	{
		UiText::Warn("%s", ColourSlots::StatusText());
		return;
	}

	if (g_settings.unlockColourSlots)
		UiText::Muted("%s", ColourSlots::StatusText());
}

void ConfigPanel::DrawKeybindsTab()
{
	if (m_capture >= 0)
		Capture();

	DrawFunctionRow();

	if (ImGui::BeginTable("##keybinds", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn("Action");
		ImGui::TableSetupColumn("Key");
		ImGui::TableSetupColumn("");
		ImGui::TableHeadersRow();

		for (int i = 0; i < Hotkeys::Action_Count; ++i)
			DrawBindRow(static_cast<Hotkeys::Action>(i));

		ImGui::EndTable();
	}

	ImGui::Spacing();
	DrawPadSection();
	ImGui::Spacing();
	ImGui::SeparatorText("Camera mode");
	StageCameraBinds::Draw();
	ImGui::Spacing();

	ImGui::TextDisabled("%s", m_capture >= 0 ? "Press the key you want, or Escape to cancel."
		: "Changes are saved to MBTL-IM\\Config\\Keybinds.ini right away.");

	DrawConflicts();
}

void ConfigPanel::DrawPadSection()
{
	if (m_padCapture >= 0)
		CapturePad();

	ImGui::SeparatorText("Controller");
	UiText::Muted("Click Change, hold the buttons you want together, then release them.");

	if (!ImGui::BeginTable("##padbinds", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingStretchProp))
	{
		return;
	}

	ImGui::TableSetupColumn("Action");
	ImGui::TableSetupColumn("Buttons");
	ImGui::TableSetupColumn("");
	ImGui::TableHeadersRow();

	for (int i = 0; i < Hotkeys::Action_Count; ++i)
	{
		if (Hotkeys::TakesPad(static_cast<Hotkeys::Action>(i)))
			DrawPadRow(static_cast<Hotkeys::Action>(i));
	}

	ImGui::EndTable();
}

void ConfigPanel::DrawPadRow(Hotkeys::Action action)
{
	const bool capturing = m_padCapture == action;
	const std::string buttons = PadCombo::Format(capturing ? m_padCombo.Collected() : Hotkeys::Pad(action));
	const char* const empty = capturing ? "press the buttons" : "none";

	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::TextUnformatted(Hotkeys::Label(action));

	ImGui::TableNextColumn();
	ImGui::TextUnformatted(buttons.empty() ? empty : buttons.c_str());

	ImGui::TableNextColumn();
	ImGui::PushID("pad");
	ImGui::PushID(action);

	if (ImGui::SmallButton(capturing ? "Cancel" : "Change"))
	{
		CancelCapture();

		if (!capturing)
		{
			m_padCapture = action;
			m_padCombo.Begin();
			KeyboardCapture::SetKeyCaptureActive(true);
		}
	}

	ImGui::SameLine();

	if (ImGui::SmallButton("Clear"))
		Hotkeys::SetPad(action, 0);

	ImGui::PopID();
	ImGui::PopID();
}

void ConfigPanel::CapturePad()
{
	KeyboardCapture::SetKeyCaptureActive(true);

	if (!Hotkeys::AnyPad())
		PadState::Poll();

	const PadCombo::Buttons combo = m_padCombo.Feed(PadState::Held());

	if (combo == 0)
		return;

	Hotkeys::SetPad(static_cast<Hotkeys::Action>(m_padCapture), combo);
	CancelCapture();
}

void ConfigPanel::BeginCapture(int row)
{
	m_padCapture = -1;
	m_capture = m_capture == row ? -1 : row;
	KeyboardCapture::SetKeyCaptureActive(m_capture >= 0);
}

void ConfigPanel::Capture()
{
	KeyboardCapture::SetKeyCaptureActive(true);

	const int pressed = PollPressedKey();

	if (pressed == 0)
		return;

	if (pressed == VK_ESCAPE)
	{
		CancelCapture();
		return;
	}

	if (m_capture == kFunctionRow)
	{
		Hotkeys::SetFunctionKey(pressed);
		CancelCapture();
		return;
	}

	const Hotkeys::Action action = static_cast<Hotkeys::Action>(m_capture);

	KeyBind bind = Hotkeys::Bind(action);
	bind.key = pressed;
	Hotkeys::SetBind(action, bind);

	CancelCapture();
}

void ConfigPanel::DrawFunctionRow()
{
	const bool capturing = m_capture == kFunctionRow;
	const int key = Hotkeys::FunctionKey().key;

	ImGui::TextUnformatted("Function key");
	ImGui::SameLine();
	ImGui::TextDisabled("hold it for keys marked Fn");

	ImGui::PushID("function");

	if (ImGui::SmallButton(capturing ? "Cancel" : "Change"))
		BeginCapture(kFunctionRow);

	ImGui::SameLine();
	ImGui::TextUnformatted(capturing ? "press a key" : (key != 0 ? GetNameFromVirtualKey(key) : "none"));

	ImGui::PopID();
}

void ConfigPanel::DrawBindRow(Hotkeys::Action action)
{
	const bool capturing = m_capture == action;
	const KeyBind& bind = Hotkeys::Bind(action);

	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::TextUnformatted(Hotkeys::Label(action));

	ImGui::TableNextColumn();
	ImGui::PushID(action);

	ImGui::TextUnformatted(capturing ? "press a key" : (bind.key != 0 ? GetNameFromVirtualKey(bind.key) : "none"));
	ImGui::SameLine();

	bool function = bind.function;

	if (ImGui::Checkbox("Fn", &function))
	{
		KeyBind changed = bind;
		changed.function = function;
		Hotkeys::SetBind(action, changed);
	}

	ImGui::TableNextColumn();

	if (ImGui::SmallButton(capturing ? "Cancel" : "Change"))
		BeginCapture(action);

	ImGui::SameLine();

	if (ImGui::SmallButton("Clear"))
		Hotkeys::SetBind(action, KeyBind());

	ImGui::PopID();
}

void ConfigPanel::DrawConflicts()
{
	for (int i = 0; i < Hotkeys::Action_Count; ++i)
	{
		const Hotkeys::Action mine = static_cast<Hotkeys::Action>(i);

		for (int k = i + 1; k < Hotkeys::Action_Count; ++k)
		{
			const Hotkeys::Action theirs = static_cast<Hotkeys::Action>(k);

			if (!KeyBinds::SameKey(Hotkeys::Bind(mine), Hotkeys::Bind(theirs)))
				continue;

			UiText::Warn("%s and %s both use %s.", Hotkeys::Label(mine), Hotkeys::Label(theirs),
				Hotkeys::Describe(mine));
		}
	}
}
