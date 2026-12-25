#include "Overlay/Panels/TrainingPanel.h"

#include "Core/Hotkeys.h"
#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Overlay/FrameMeterHud.h"
#include "Overlay/Hud/HealthReadout.h"
#include "Overlay/Hud/ProrationHud.h"
#include "Overlay/Panels/ReversalControls.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Window/HitboxOverlay.h"
#include "Overlay/WindowContainer/WindowContainer.h"
#include "Performance/StageColor.h"
#include "Palette/Characters.h"
#include "Palette/PaletteOwner.h"
#include "Stages/StageNames.h"
#include "Training/BattleHud.h"
#include "Training/CharacterDraw.h"
#include "Training/CutInDraw.h"
#include "Training/Dummy/DummyScript.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/Dummy/ReversalDelay.h"
#include "Training/FrameMeter.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"
#include "Training/QuickTraining.h"
#include "Training/SaveStates/LoadShortcut.h"
#include "Training/SaveStates/TrainingSaveStates.h"

#include <imgui.h>

#include <cfloat>
#include <cstdio>
#include <cstring>

namespace {

constexpr float kOptionWidth = 160.0f;
constexpr float kShortcutWidth = 200.0f;
constexpr const char* kFrameMeter = "FrameMeter";
constexpr const char* kTraining = "Training";
constexpr const char* kVideo = "Video";
constexpr int kGreenScreen = 0x00FF00;
constexpr int kColourChannels = 3;
constexpr int kChannelBits = 8;
constexpr int kChannelMask = 0xFF;
constexpr float kChannelMax = 255.0f;

void UnpackColour(int rgb, float* colour)
{
	for (int i = 0; i < kColourChannels; ++i)
		colour[i] = ((rgb >> ((kColourChannels - 1 - i) * kChannelBits)) & kChannelMask) / kChannelMax;
}

int PackColour(const float* colour)
{
	int rgb = 0;

	for (int i = 0; i < kColourChannels; ++i)
		rgb = (rgb << kChannelBits) | static_cast<int>(colour[i] * kChannelMax + 0.5f);

	return rgb;
}

void SavedCheckbox(const char* label, bool* value, const char* key, const char* tooltip)
{
	if (ImGui::Checkbox(label, value))
		Settings::SaveBool(kFrameMeter, key, *value);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", tooltip);
}

void DrawPlayerSideFilter(const char* id, bool (*isHidden)(int), void (*setHidden)(int, bool))
{
	ImGui::Indent();
	ImGui::PushID(id);

	bool p1 = isHidden(0);
	if (ImGui::Checkbox("Player 1", &p1))
		setHidden(0, p1);

	ImGui::SameLine();

	bool p2 = isHidden(1);
	if (ImGui::Checkbox("Player 2", &p2))
		setHidden(1, p2);

	ImGui::PopID();
	ImGui::Unindent();
}

int ManualResumeDelay(const FrameMeter::AutoPauseConfig& config)
{
	return config.resumeDelay && config.delayOnManualPause ? config.resumeDelayFrames : 0;
}

void DrawStopList(const char* label, const char* tooltip, bool& enabled, int* stops)
{
	ImGui::PushID(label);
	ImGui::Checkbox(label, &enabled);

	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(Ui::Scaled(340.0f));
		ImGui::TextUnformatted(tooltip);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}

	ImGui::BeginDisabled(!enabled);

	int used = 0;
	int highest = 0;
	for (int i = 0; i < FrameMeter::kComboStops; ++i)
	{
		if (stops[i] <= 0)
			continue;

		++used;
		if (stops[i] > highest)
			highest = stops[i];
	}

	int removeAt = -1;

	for (int i = 0; i < FrameMeter::kComboStops; ++i)
	{
		if (stops[i] <= 0)
			continue;

		ImGui::PushID(i);
		Ui::SetItemWidth(70.0f);

		if (ImGui::InputInt("##stop", &stops[i], 0))
		{
			if (stops[i] < FrameMeter::kMinComboHits)
				stops[i] = FrameMeter::kMinComboHits;
			if (stops[i] > FrameMeter::kMaxComboHits)
				stops[i] = FrameMeter::kMaxComboHits;
		}

		ImGui::SameLine();
		if (ImGui::SmallButton("-"))
			removeAt = i;

		ImGui::PopID();
	}

	if (removeAt >= 0)
	{
		for (int i = removeAt; i + 1 < FrameMeter::kComboStops; ++i)
			stops[i] = stops[i + 1];

		stops[FrameMeter::kComboStops - 1] = 0;
	}

	if (used < FrameMeter::kComboStops && ImGui::SmallButton("Add"))
	{
		for (int i = 0; i < FrameMeter::kComboStops; ++i)
		{
			if (stops[i] > 0)
				continue;

			stops[i] = highest + 1 > FrameMeter::kMaxComboHits ? FrameMeter::kMaxComboHits : highest + 1;
			break;
		}
	}

	ImGui::EndDisabled();
	ImGui::PopID();
}

}

TrainingPanel::TrainingPanel(const WindowContainer& windows)
	: m_windows(windows)
{
}

bool TrainingPanel::DrawWindowButton(int type, const char* open, const char* close) const
{
	IWindow* const window = m_windows.GetWindow(static_cast<WindowType>(type));

	if (window == nullptr)
		return false;

	if (!ImGui::Button(window->IsOpen() ? close : open))
		return false;

	window->Toggle();
	return true;
}

void TrainingPanel::Draw()
{
	if (!GameState::AllowsTrainingTools())
	{
		UiText::Muted("%s", GameState::StatusText());
		DrawHitboxControls();
		DrawFrameMeterControls();
		DrawHealthControls();
		DrawProrationControls();
		DrawHudControls();
		DrawCharacterControls();
		DrawEffectControls();
		DrawCutInControls();
		ImGui::Spacing();
		DrawQuickTrainingControls();
		return;
	}

	DrawHitboxControls();
	DrawFrameMeterControls();
	DrawHealthControls();
	DrawProrationControls();
	DrawHudControls();
	DrawCharacterControls();
	DrawEffectControls();
	DrawCutInControls();
	ImGui::Spacing();
	DrawFrameStepControls();
	DrawSaveStatesControls();
	DrawQuickTrainingControls();
	DrawAutoPauseControls();
	DrawTimingControls();
	DrawDummyScriptControls();
	DrawReversalControls();
	DrawExtras();
	DrawHitboxTypes();
	DrawFrameMeterOptions();
	PersistAutoPause();
}

void TrainingPanel::DrawLoadShortcut()
{
	const int selected = LoadShortcut::Selected();

	ImGui::SetNextItemWidth(Ui::Scaled(kShortcutWidth));

	if (ImGui::BeginCombo("Load shortcut", LoadShortcut::At(selected).name))
	{
		for (int i = 0; i < LoadShortcut::kDirections; ++i)
		{
			if (ImGui::Selectable(LoadShortcut::At(i).name, i == selected))
				LoadShortcut::Select(i);
		}

		ImGui::EndCombo();
	}

	UiText::Muted("The direction is ignored after the load until you release it.");
	UiText::Muted("Every direction except Up-Right and Up-Left replaces one of the game's own position resets.");
	UiText::Muted("Controller buttons for save and load: Config > Keybinds.");
}

void TrainingPanel::DrawSaveStatesControls()
{
	if (!TrainingSaveStates::IsAvailable())
		return;

	if (!ImGui::TreeNode("Save states"))
		return;

	const int selected = TrainingSaveStates::SelectedSlot();

	for (int i = 0; i < TrainingSaveStates::kSlotCount; ++i)
	{
		if (i > 0 && i != 5)
			ImGui::SameLine();

		const bool filled = TrainingSaveStates::HasSlot(i);
		const bool active = i == selected;

		char label[16] = {};
		sprintf_s(label, filled ? "%d*##slot%d" : "%d##slot%d", i + 1, i);

		if (active)
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));

		if (ImGui::Button(label, Ui::Scaled(42.0f, 0.0f)))
			TrainingSaveStates::SelectSlot(i);

		if (active)
			ImGui::PopStyleColor();
	}

	ImGui::Spacing();

	if (ImGui::Button("Save slot"))
		TrainingSaveStates::RequestSave();

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_SaveState));

	ImGui::SameLine();
	ImGui::BeginDisabled(!TrainingSaveStates::HasSlot(selected));
	if (ImGui::Button("Load slot"))
		TrainingSaveStates::RequestLoad();
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_LoadState));

	ImGui::SameLine();
	ImGui::BeginDisabled(!TrainingSaveStates::HasSlot(selected));
	if (ImGui::SmallButton("Clear"))
		TrainingSaveStates::ClearSlot(selected);
	ImGui::EndDisabled();

	DrawLoadShortcut();
	ImGui::TreePop();
}

void TrainingPanel::DrawQuickTrainingControls()
{
	if (!ImGui::TreeNode("Fast Training"))
		return;

	auto drawSide = [](const char* prefix, int& chara, const char* charaKey, int& colour, const char* colourKey)
	{
		ImGui::PushID(prefix);
		Ui::SetItemWidth(160.0f);
		const char* preview = (chara >= 0 && chara < Characters::kCount) ? Characters::Name(chara) : "Shiki";
		if (ImGui::BeginCombo(prefix, preview))
		{
			for (int i = 0; i < Characters::kCount; ++i)
			{
				if (ImGui::Selectable(Characters::Name(i), i == chara))
				{
					chara = i;
					Settings::SaveInt(kTraining, charaKey, chara);
				}
			}
			ImGui::EndCombo();
		}

		ImGui::SameLine();
		Ui::SetItemWidth(80.0f);
		int displayColour = colour + 1;
		if (ImGui::InputInt("Colour", &displayColour, 1))
		{
			if (displayColour < 1)
				displayColour = 1;
			if (displayColour > 42)
				displayColour = 42;
			colour = displayColour - 1;
			Settings::SaveInt(kTraining, colourKey, colour);
		}
		ImGui::PopID();
	};

	drawSide("P1", g_settings.quickTrainingP1Chara, "QuickTrainingP1Chara",
		g_settings.quickTrainingP1Colour, "QuickTrainingP1Colour");
	drawSide("P2", g_settings.quickTrainingP2Chara, "QuickTrainingP2Chara",
		g_settings.quickTrainingP2Colour, "QuickTrainingP2Colour");

	Ui::SetItemWidth(200.0f);
	const char* stageLabel = StageNames::Mbtl(g_settings.quickTrainingStage);
	char stagePreview[64] = {};
	sprintf_s(stagePreview, "%02d: %s", g_settings.quickTrainingStage, stageLabel != nullptr ? stageLabel : "Stage");

	if (ImGui::BeginCombo("Stage", stagePreview))
	{
		for (int i = 0; i < 32; ++i)
		{
			const char* name = StageNames::Mbtl(i);
			if (name == nullptr || name[0] == '\0')
				continue;

			char item[64] = {};
			sprintf_s(item, "%02d: %s", i, name);
			if (ImGui::Selectable(item, i == g_settings.quickTrainingStage))
			{
				g_settings.quickTrainingStage = i;
				Settings::SaveInt(kTraining, "QuickTrainingStage", i);
			}
		}
		ImGui::EndCombo();
	}

	ImGui::Spacing();
	const bool canLaunch = QuickTraining::CanLaunchNow();
	ImGui::BeginDisabled(!canLaunch);
	if (ImGui::Button("Launch Fast Training now"))
		QuickTraining::LaunchFromMainMenu();
	ImGui::EndDisabled();

	if (!QuickTraining::IsAvailable())
		UiText::Warn("%s", QuickTraining::StatusText());
	else if (!canLaunch)
		UiText::Muted("Select FAST TRAINING on the Main Menu, or open this tab on the Main Menu to launch.");

	ImGui::TreePop();
}

void TrainingPanel::DrawDummyScriptControls()
{
	if (!PlayerControl::IsAvailable() && !DummyScript::HasSlotSupport())
		return;

	if (!ImGui::TreeNode("Dummy script"))
		return;

	static char s_text[2][4096] = { "W12\n5A\n", "W12\n[4]\nW30\n]4[\n236C\n" };
	static char s_name[2][64] = { "", "" };
	static int s_selected[2] = { -1, -1 };
	static int s_slot = 0;

	DummyScript::RefreshLibrary();

	if (ImGui::BeginTabBar("##dummyscripttabs"))
	{
		for (int side = 0; side < 2; ++side)
		{
			const char* const tabLabel = side == 0 ? "P1" : "P2";
			if (!ImGui::BeginTabItem(tabLabel))
				continue;

			ImGui::PushID(side);
			const bool isDummy = side == PlayerControl::GetDummySide();
			const int chara = PaletteOwner::CharaNumber(side);

			static DummyScript::Frame s_parsed[DummyScript::kMaxFrames];
			int frameCount = 0;
			char error[128] = {};
			const bool valid = DummyScript::Parse(s_text[side], s_parsed, DummyScript::kMaxFrames,
				frameCount, error, sizeof(error));

			const bool running = PlayerControl::IsScriptRunning(side) || (isDummy && DummyScript::IsPlaying());

			if (!running)
			{
				ImGui::BeginDisabled(!valid || frameCount <= 0);
				if (ImGui::Button("Play"))
				{
					if (isDummy && DummyScript::HasSlotSupport() && DummyScript::WriteToSlot(s_slot, s_text[side]))
						DummyScript::Play(s_slot);
					else
						PlayerControl::RunScript(side, s_parsed, frameCount);
				}
				ImGui::EndDisabled();
			}
			else if (ImGui::Button("Stop"))
			{
				PlayerControl::StopScript(side);
				if (isDummy)
					DummyScript::Stop();
			}

			ImGui::SameLine();
			if (valid)
				ImGui::TextDisabled("%d frames", frameCount);
			else
				UiText::Warn("%s", error);

			if (isDummy && DummyScript::HasSlotSupport())
			{
				Ui::SetItemWidth(80.0f);
				const char* const kSlots[] = { "Slot 1", "Slot 2", "Slot 3", "Slot 4", "Slot 5" };
				ImGui::Combo("##slot", &s_slot, kSlots, 5);

				ImGui::SameLine();
				ImGui::BeginDisabled(!valid || frameCount <= 0);
				if (ImGui::Button("Write to slot"))
					DummyScript::WriteToSlot(s_slot, s_text[side]);
				ImGui::EndDisabled();

				ImGui::SameLine();
				if (ImGui::Button("Read from slot"))
					DummyScript::ReadFromSlot(s_slot, s_text[side], sizeof(s_text[side]));
			}

			ImGui::InputTextMultiline("##script", s_text[side], sizeof(s_text[side]),
				Ui::Scaled(-1.0f, 120.0f));

			Ui::SetItemWidth(160.0f);
			ImGui::InputTextWithHint("##name", "script name", s_name[side], sizeof(s_name[side]));
			ImGui::SameLine();
			if (ImGui::Button("Save"))
				DummyScript::Save(side, s_name[side], s_text[side]);

			const int total = DummyScript::GetLibraryCount();
			int matching = 0;
			for (int i = 0; i < total; ++i)
			{
				if (DummyScript::GetLibraryChara(i) == chara)
					++matching;
			}

			if (matching > 0)
			{
				Ui::SetItemWidth(200.0f);
				const char* preview = (s_selected[side] >= 0 && s_selected[side] < total)
					? DummyScript::GetLibraryName(s_selected[side])
					: "saved scripts...";

				if (ImGui::BeginCombo("##library", preview))
				{
					for (int i = 0; i < total; ++i)
					{
						if (DummyScript::GetLibraryChara(i) != chara)
							continue;

						const bool sel = s_selected[side] == i;
						if (ImGui::Selectable(DummyScript::GetLibraryName(i), sel))
						{
							s_selected[side] = i;
							strncpy_s(s_name[side], DummyScript::GetLibraryName(i), _TRUNCATE);
							DummyScript::LoadFromLibrary(i, s_text[side], sizeof(s_text[side]));
						}
					}
					ImGui::EndCombo();
				}

				ImGui::SameLine();
				ImGui::BeginDisabled(s_selected[side] < 0 || s_selected[side] >= total);
				if (ImGui::Button("Delete"))
				{
					if (DummyScript::DeleteFromLibrary(s_selected[side]))
						s_selected[side] = -1;
				}
				ImGui::EndDisabled();
			}

			const char* const status = DummyScript::GetStatus();
			if (status != nullptr && status[0] != '\0')
				UiText::Muted("%s", status);

			ImGui::PopID();
			ImGui::EndTabItem();
		}

		ImGui::EndTabBar();
	}

	DrawWindowButton(WindowType_DummyScriptGuide, "Script guide...", "Close script guide");
	ImGui::TreePop();
}

void TrainingPanel::DrawReversalControls()
{
	if (!ReversalDelay::IsAvailable() || !ImGui::TreeNode("Reversal action"))
		return;

	ReversalControls::Draw();
	ImGui::TreePop();
}

void TrainingPanel::DrawExtras()
{
	if (!ImGui::TreeNode("Extras"))
		return;

	DrawStageColourControls();
	ImGui::TreePop();
}

void TrainingPanel::DrawStageColourControls()
{
	if (!StageColor::IsAvailable())
	{
		UiText::Warn("Flat colour stage: %s", StageColor::StatusText());
		return;
	}

	if (ImGui::Checkbox("Flat colour stage", &g_settings.flatStage))
	{
		StageColor::Apply();
		Settings::SaveBool(kVideo, "FlatStage", g_settings.flatStage);
	}

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Replaces the stage with a solid colour for chroma keying. Characters, effects and the HUD are "
			"untouched.");

	if (!g_settings.flatStage)
		return;

	float colour[kColourChannels] = {};
	UnpackColour(g_settings.flatStageColour, colour);

	if (ImGui::ColorEdit3("##stagecolour", colour, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
	{
		g_settings.flatStageColour = PackColour(colour);
		StageColor::Apply();
	}

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveInt(kVideo, "FlatStageColour", g_settings.flatStageColour);

	ImGui::SameLine();

	if (!ImGui::Button("Green"))
		return;

	g_settings.flatStageColour = kGreenScreen;
	StageColor::Apply();
	Settings::SaveInt(kVideo, "FlatStageColour", g_settings.flatStageColour);
}

void TrainingPanel::DrawFrameMeterControls()
{
	bool visible = FrameMeterHud::IsVisible();

	if (ImGui::Checkbox("Frame meter", &visible))
		FrameMeterHud::SetVisible(visible);

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_ToggleFrameMeter));

	if (visible && FrameMeterHud::FontFailed())
		UiText::Warn("The game font did not load. The meter shows without numbers.");
}

void TrainingPanel::DrawHealthControls()
{
	bool visible = HealthReadout::IsVisible();
	if (ImGui::Checkbox("Health values", &visible))
		HealthReadout::SetVisible(visible);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Shows the exact health and recoverable red health under each health bar. Offline only.");
}

void TrainingPanel::DrawProrationControls()
{
	bool visible = ProrationHud::IsVisible();
	if (ImGui::Checkbox("Proration info", &visible))
		ProrationHud::SetVisible(visible);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Shows live combo proration, next-hit scaling, combo timer and damage. Offline training only.");
}

void TrainingPanel::DrawFrameMeterOptions()
{
	if (!ImGui::TreeNode("Frame meter options"))
		return;

	Ui::SetItemWidth(kOptionWidth);
	ImGui::SliderFloat("Size", &g_settings.frameMeterScale, 0.5f, 4.0f, "%.2fx");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveFloat(kFrameMeter, "Scale", g_settings.frameMeterScale);

	Ui::SetItemWidth(kOptionWidth);
	ImGui::SliderInt("Opacity", &g_settings.frameMeterOpacity, 10, 100, "%d%%");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveInt(kFrameMeter, "Opacity", g_settings.frameMeterOpacity);

	SavedCheckbox("Count band", &g_settings.frameMeterCounts, "BandCounts",
		"Shows how many frames each finished band lasted, at the end of the band.");
	ImGui::SameLine();
	SavedCheckbox("Hitstun, gap and flash", &g_settings.frameMeterTotals, "LineTotals",
		"A line above and below the bars with totals for blockstun, hitstun, gaps, super flash and damage.");
	SavedCheckbox("Status Row", &g_settings.frameMeterAttributes, "AttributeRow",
		"Thin row under each bar showing what the character is invulnerable to and when it can clash.");
	SavedCheckbox("Attack Row", &g_settings.frameMeterAttackRow, "AttackRow",
		"Thin row above each bar showing Head, Foot or Air attack properties on active frames.");
	SavedCheckbox("Place automatically", &g_settings.frameMeterAuto, "PlaceAutomatically",
		"Centres the meter near the bottom of the screen at any window size.");

	if (!g_settings.frameMeterAuto)
	{
		SavedCheckbox("Move the meter with the mouse", &g_settings.frameMeterDrag, "MouseDrag",
			"Drag the meter to where you want it.");

		Ui::SetItemWidth(kOptionWidth);
		ImGui::DragInt("X", &g_settings.frameMeterX, 2.0f, 0, 4096);

		if (ImGui::IsItemDeactivatedAfterEdit())
			Settings::SaveInt(kFrameMeter, "PositionX", g_settings.frameMeterX);

		Ui::SetItemWidth(kOptionWidth);
		ImGui::DragInt("Y", &g_settings.frameMeterY, 2.0f, 0, 4096);

		if (ImGui::IsItemDeactivatedAfterEdit())
			Settings::SaveInt(kFrameMeter, "PositionY", g_settings.frameMeterY);
	}

	SavedCheckbox("Log frame meter data", &g_settings.frameMeterTrace, "Trace",
		"Writes one line per player per frame to the log. Turn it on only if a colour looks wrong, then send the "
		"log.");

	DrawWindowButton(WindowType_FrameMeterLegend, "Frame Meter Doc.", "Close Frame Meter Doc.");
	ImGui::TreePop();
}

void TrainingPanel::DrawHudControls()
{
	if (!BattleHud::IsAvailable())
	{
		UiText::Warn("Hide the HUD: %s", BattleHud::StatusText());
		return;
	}

	bool hidden = BattleHud::IsHidden();

	if (ImGui::Checkbox("Hide the HUD", &hidden))
		BattleHud::SetHidden(hidden);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Hides the gauges, the timer and the training info, like the game does in cinematics. "
			"Offline only.");

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_HideHud));
}

void TrainingPanel::DrawCharacterControls()
{
	if (!CharacterDraw::IsAvailable())
	{
		UiText::Warn("Hide the characters: %s", CharacterDraw::StatusText());
		return;
	}

	bool hidden = CharacterDraw::IsHidden();

	if (ImGui::Checkbox("Hide the characters", &hidden))
		CharacterDraw::SetHidden(hidden);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Stops drawing the characters. The match keeps running as normal, and the stage and HUD "
			"stay. Offline only.");

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_HideCharacters));

	if (!hidden)
		return;

	DrawPlayerSideFilter("hide_characters", CharacterDraw::PlayerHidden, CharacterDraw::SetPlayerHidden);
}

void TrainingPanel::DrawEffectControls()
{
	if (!CharacterDraw::IsAvailable())
		return;

	bool hidden = CharacterDraw::EffectsHidden();

	if (ImGui::Checkbox("Hide effects", &hidden))
		CharacterDraw::SetEffectsHidden(hidden);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Stops drawing projectiles, hit sparks and super effects. Offline only.");

	if (!hidden)
		return;

	DrawPlayerSideFilter("hide_effects", CharacterDraw::EffectsPlayerHidden, CharacterDraw::SetEffectsPlayerHidden);
}

void TrainingPanel::DrawCutInControls()
{
	if (!CutInDraw::IsAvailable())
	{
		UiText::Warn("Hide EX / super flash: %s", CutInDraw::StatusText());
		return;
	}

	bool hidden = CutInDraw::IsHidden();

	if (ImGui::Checkbox("Hide EX / super flash", &hidden))
		CutInDraw::SetHidden(hidden);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Hides the EX and Arc Drive blue background, screen darkening and cut-in portrait. "
			"Useful with Flat colour stage. Offline only.");

	if (!hidden)
		return;

	DrawPlayerSideFilter("hide_cutin", CutInDraw::PlayerHidden, CutInDraw::SetPlayerHidden);
}

void TrainingPanel::DrawHitboxControls()
{
	IWindow* const overlay = m_windows.GetWindow(WindowType_HitboxOverlay);

	if (overlay == nullptr)
		return;

	bool open = overlay->IsOpen();

	if (ImGui::Checkbox("Hitbox viewer", &open))
		open ? overlay->Open() : overlay->Close();

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_ToggleHitbox));

	if (!HitboxOverlay::IsAvailable())
		UiText::Warn("%s", HitboxOverlay::StatusText());
}

void TrainingPanel::DrawHitboxTypes()
{
	HitboxOverlay* const overlay = m_windows.GetWindow<HitboxOverlay>(WindowType_HitboxOverlay);

	if (overlay == nullptr || !ImGui::TreeNode("Hitbox types"))
		return;

	if (ImGui::Checkbox("Show origin", &g_settings.hitboxShowOrigin))
		Settings::SaveBool("Hitbox", "ShowOrigin", g_settings.hitboxShowOrigin);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Draws a cross at each object's position. Its boxes are placed from that point.");

	if (ImGui::BeginTable("##boxtypes", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingStretchProp))
	{
		const float swatch = ImGui::GetFontSize();

		ImGui::TableSetupColumn("Type");
		ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
		ImGui::TableSetupColumn("Fill");
		ImGui::TableSetupColumn("Outline");
		ImGui::TableHeadersRow();

		for (int i = 0; i < HitboxOverlay::CategoryCount(); ++i)
		{
			HitboxOverlay::CategorySettings& settings = overlay->Category(i);

			ImGui::PushID(i);
			ImGui::TableNextRow();

			ImGui::TableNextColumn();
			ImGui::ColorButton("##swatch", ImGui::ColorConvertU32ToFloat4(HitboxOverlay::CategoryColor(i)),
				ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(swatch, swatch));
			ImGui::SameLine();
			ImGui::TextUnformatted(HitboxOverlay::CategoryName(i));

			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", HitboxOverlay::CategorySummary(i));

			ImGui::TableNextColumn();
			ImGui::Checkbox("##on", &settings.enabled);

			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::SliderFloat("##fill", &settings.fillAlpha, 0.0f, 1.0f, "%.2f");

			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::SliderFloat("##outline", &settings.outlineAlpha, 0.0f, 1.0f, "%.2f");

			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	ImGui::Spacing();
	DrawWindowButton(WindowType_HitboxLegend, "Hitbox Doc.", "Close Hitbox Doc.");
	ImGui::TreePop();
}

void TrainingPanel::DrawFrameStepControls()
{
	if (!FrameStepper::IsImplemented())
	{
		UiText::Warn("Pause: %s", FrameStepper::StatusText());
		return;
	}

	bool paused = FrameStepper::IsPaused();

	if (ImGui::Checkbox("Pause", &paused))
		FrameStepper::SetPaused(paused);

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_FreezeFrame));

	ImGui::BeginDisabled(!paused);

	if (ImGui::Button("Next frame"))
		FrameStepper::RequestStep(1);

	ImGui::SameLine();
	ImGui::TextDisabled("(%s)", Hotkeys::Describe(Hotkeys::Action_StepForward));

	ImGui::EndDisabled();

	DrawFreezeModeCombo();
}

void TrainingPanel::DrawFreezeModeCombo()
{
	const FrameStepper::FreezeMode modes[] =
	{
		FrameStepper::FreezeMode::TickSuppress,
		FrameStepper::FreezeMode::StopTime
	};

	const bool forced = FrameStepper::IsModeForced();
	const FrameStepper::FreezeMode current = FrameStepper::GetEffectiveMode();

	Ui::SetItemWidth(kOptionWidth);
	ImGui::BeginDisabled(forced);

	if (ImGui::BeginCombo("Pause mode", FrameStepper::GetModeName(current)))
	{
		for (FrameStepper::FreezeMode mode : modes)
		{
			const bool supported = FrameStepper::IsModeSupported(mode);
			ImGui::BeginDisabled(!supported);

			if (ImGui::Selectable(FrameStepper::GetModeName(mode), mode == current))
			{
				FrameStepper::SetMode(mode);
				g_settings.freezeMode = mode == FrameStepper::FreezeMode::StopTime ? 1 : 0;
				Settings::SaveInt(kTraining, "FreezeMode", g_settings.freezeMode);
			}

			ImGui::EndDisabled();
		}

		ImGui::EndCombo();
	}

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
	{
		ImGui::SetTooltip(forced
			? "Replays always pause with Tick stop."
			: "Tick stop freezes the whole battle tick.\nHitstun Stop uses MBTL's stop-time queue so menus keep working.");
	}

	if (forced)
	{
		ImGui::SameLine();
		ImGui::TextDisabled("(forced in replay)");
	}
}

void TrainingPanel::DrawAutoPauseControls()
{
	if (!FrameStepper::IsImplemented())
		return;

	FrameMeter::AutoPauseConfig config = FrameMeter::GetAutoPause();
	FrameStepper::SetManualResumeDelay(ManualResumeDelay(config));
	const FrameMeter::AutoPauseConfig before = config;

	if (!ImGui::TreeNode("Auto pause"))
		return;

	ImGui::Checkbox("P1", &config.player[0]);
	ImGui::SameLine();
	ImGui::Checkbox("P2", &config.player[1]);
	ImGui::SameLine();
	ImGui::TextDisabled("Watch");

	if (ImGui::BeginTable("autopausetriggers", 2, ImGuiTableFlags_SizingStretchSame))
	{
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::Checkbox("Move starts", &config.onMoveStarts);

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Pauses on the first startup frame of a move.");

		ImGui::TableNextColumn();
		ImGui::Checkbox("Hit lands", &config.onHit);

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Pauses on every hit that connects using the game's combo counter.");

		ImGui::EndTable();
	}

	if (ImGui::BeginTable("autopausestops", 2, ImGuiTableFlags_SizingStretchSame))
	{
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		DrawStopList("Combo count", "Stops on each of these hit counts.", config.onComboHits, config.comboStop);

		ImGui::TableNextColumn();
		DrawStopList("Block count", "Stops on each of these blocked hit counts.", config.onBlockedHits, config.blockStop);

		ImGui::EndTable();
	}

	int blockedMode = config.blockedAllowsGaps ? 1 : 0;
	Ui::SetItemWidth(220.0f);
	const char* const kBlockedModes[] = { "True blockstring only", "Any blocked hits" };
	if (ImGui::Combo("##blockcounting", &blockedMode, kBlockedModes, 2))
		config.blockedAllowsGaps = blockedMode == 1;

	ImGui::TreePop();

	if (std::memcmp(&config, &before, sizeof(config)) != 0)
		FrameMeter::SetAutoPause(config);
}

void TrainingPanel::DrawTimingControls()
{
	if (!FrameStepper::IsImplemented())
		return;

	FrameMeter::AutoPauseConfig config = FrameMeter::GetAutoPause();
	const FrameMeter::AutoPauseConfig before = config;

	if (!ImGui::TreeNode("Timing"))
		return;

	Ui::SetItemWidth(90.0f);
	if (ImGui::InputInt("frames", &config.resumeDelayFrames, 0))
	{
		if (config.resumeDelayFrames < FrameMeter::kMinResumeFrames)
			config.resumeDelayFrames = FrameMeter::kMinResumeFrames;
		if (config.resumeDelayFrames > FrameMeter::kMaxResumeFrames)
			config.resumeDelayFrames = FrameMeter::kMaxResumeFrames;
	}

	ImGui::TextDisabled("Dummy lead-in");
	ImGui::Checkbox("Recording", &config.onDummyRecord);

	ImGui::BeginDisabled(!config.onDummyRecord);
	Ui::SetItemWidth(220.0f);
	const char* const kLeadInModes[] = { "Warm up", "Still" };
	ImGui::Combo("##leadinmode", &config.leadInMode, kLeadInModes, 2);
	ImGui::EndDisabled();

	ImGui::Separator();
	ImGui::TextDisabled("Delay before resuming a pause");

	ImGui::Checkbox("Move starts##delay", &config.delayOnMoveStarts);
	ImGui::SameLine();
	ImGui::Checkbox("Hit lands##delay", &config.delayOnHitLands);
	ImGui::SameLine();
	ImGui::Checkbox("Manual pause##delay", &config.delayOnManualPause);

	ImGui::Checkbox("Combo count##delay", &config.delayOnComboReaches);
	ImGui::SameLine();
	ImGui::Checkbox("Block count##delay", &config.delayOnBlockReaches);

	config.resumeDelay = config.delayOnMoveStarts || config.delayOnHitLands ||
		config.delayOnComboReaches || config.delayOnBlockReaches || config.delayOnManualPause;

	ImGui::TreePop();

	if (std::memcmp(&config, &before, sizeof(config)) != 0)
		FrameMeter::SetAutoPause(config);
}

void TrainingPanel::PersistAutoPause()
{
	const FrameMeter::AutoPauseConfig config = FrameMeter::GetAutoPause();
	const int packed = FrameMeter::PackAutoPause(config);

	char stops[64] = {};
	int written = 0;
	for (int i = 0; i < FrameMeter::kComboStops; ++i)
	{
		if (config.comboStop[i] <= 0)
			continue;

		written += sprintf_s(stops + written, sizeof(stops) - written, written == 0 ? "%d" : ",%d", config.comboStop[i]);
	}

	char blockStops[64] = {};
	written = 0;
	for (int i = 0; i < FrameMeter::kComboStops; ++i)
	{
		if (config.blockStop[i] <= 0)
			continue;

		written += sprintf_s(blockStops + written, sizeof(blockStops) - written, written == 0 ? "%d" : ",%d", config.blockStop[i]);
	}

	static bool s_known = false;
	static int s_lastPacked = 0;
	static int s_lastFrames = 0;
	static char s_lastStops[64] = {};
	static char s_lastBlockStops[64] = {};

	if (s_known && packed == s_lastPacked && config.resumeDelayFrames == s_lastFrames &&
		std::strcmp(stops, s_lastStops) == 0 && std::strcmp(blockStops, s_lastBlockStops) == 0)
	{
		return;
	}

	s_known = true;
	s_lastPacked = packed;
	s_lastFrames = config.resumeDelayFrames;
	strcpy_s(s_lastStops, stops);
	strcpy_s(s_lastBlockStops, blockStops);

	FrameStepper::SetManualResumeDelay(ManualResumeDelay(config));

	g_settings.autoPausePacked = packed;
	g_settings.resumeDelayFrames = config.resumeDelayFrames;
	g_settings.autoPauseComboStops = stops;
	g_settings.autoPauseBlockStops = blockStops;

	Settings::SaveInt(kTraining, "AutoPauseOnAttack", packed);
	Settings::SaveInt(kTraining, "ResumeDelayFrames", config.resumeDelayFrames);
	Settings::SaveString(kTraining, "AutoPauseComboStops", stops);
	Settings::SaveString(kTraining, "AutoPauseBlockStops", blockStops);
}
