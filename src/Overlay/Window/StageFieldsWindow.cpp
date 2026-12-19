#include "Overlay/Window/StageFieldsWindow.h"

#include "Overlay/ComboNav.h"
#include "Overlay/StageCameraBinds.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace {

using StageFields::Value;

enum class Kind
{
	Toggle,
	Choice,
	Number,
	Colour,
};

constexpr float kWindowWidth = 460.0f;
constexpr float kWindowHeight = 620.0f;
constexpr float kFieldWidth = 220.0f;
constexpr int kMostChoices = 5;

struct Row
{
	StageFields::Id id;
	const char* label;
	const char* group;
	Kind kind;
	float speed;
	const char* format;
	const char* help;
	int choices[kMostChoices];
	int choiceCount;
};

const Row kRows[] = {
	{ StageFields::Field_Scale, "Scale", "Camera", Kind::Number, 0.001f, "%.3f",
		"How big the scenery is. Size in the Stages window changes all three at once." },
	{ StageFields::Field_Position, "Position", "Camera", Kind::Number, 0.01f, "%.2f",
		"Moves the scenery. The fighters stay where they are." },
	{ StageFields::Field_Fov, "FOV", "Camera", Kind::Number, 0.1f, "%.1f", "Field of view in degrees." },
	{ StageFields::Field_Horizon, "Vanishing point", "Camera", Kind::Number, 0.0005f, "%.4f",
		"Slides the view up or down without tilting it." },
	{ StageFields::Field_Tilt, "View rotation X", "Camera", Kind::Number, 0.1f, "%.1f",
		"Tips the scenery toward or away from the camera, in degrees." },
	{ StageFields::Field_Turn, "View rotation Y", "Camera", Kind::Number, 0.1f, "%.1f",
		"Turns the scenery left or right around the fight, in degrees." },
	{ StageFields::Field_ViewGrid, "Show grid", "View", Kind::Toggle, 0.0f, "", "Draws the game's debug grid over the stage." },
	{ StageFields::Field_Fog, "Fog", "Fog", Kind::Toggle, 0.0f, "", "Fades the far scenery into the fog colour." },
	{ StageFields::Field_FogStart, "Fog start", "Fog", Kind::Number, 0.1f, "%.2f", "How far away the fog begins." },
	{ StageFields::Field_FogEnd, "Fog end", "Fog", Kind::Number, 1.0f, "%.1f", "How far away the fog is solid." },
	{ StageFields::Field_FogColour, "Fog colour", "Fog", Kind::Colour, 0.0f, "", "The colour far scenery fades into." },
	{ StageFields::Field_Msaa, "MSAA", "Quality", Kind::Choice, 0.0f, "",
		"Antialiasing samples. 2 is what most of MBTL's stages use. The game falls back to what your graphics card can do.",
		{ 0, 2, 4, 8, 16 }, 5 },
	{ StageFields::Field_Bloom, "Bloom", "Light", Kind::Toggle, 0.0f, "", "The game's bloom on the whole screen." },
	{ StageFields::Field_ShadowLightType, "Shadow light type", "Shadows", Kind::Choice, 0.0f, "",
		"0 is a flat shadow. 1 uses the colours of the fighter. A few of the game's stages use -1.", { -1, 0, 1 }, 3 },
	{ StageFields::Field_ShadowReflection, "Shadow reflection colour", "Shadows", Kind::Colour, 0.0f, "",
		"The colour of the fighters' reflection on the floor." },
	{ StageFields::Field_ShadowSize, "Shadow size", "Shadows", Kind::Number, 0.01f, "%.3f", "How big the fighters' shadows are." },
	{ StageFields::Field_ShadowStrength, "Shadow strength", "Shadows", Kind::Number, 0.01f, "%.3f",
		"How dark the fighters' shadows are." },
	{ StageFields::Field_StageBloom, "Stage bloom", "Stage bloom", Kind::Toggle, 0.0f, "", "Glow on the bright parts of the stage." },
	{ StageFields::Field_StageBloomBrightness, "Brightness", "Stage bloom", Kind::Number, 0.01f, "%.3f",
		"How bright a part has to be to glow." },
	{ StageFields::Field_StageBloomPower, "Power", "Stage bloom", Kind::Number, 0.01f, "%.3f", "How strong the glow is." },
	{ StageFields::Field_StageBloomRed, "Red", "Stage bloom", Kind::Number, 0.01f, "%.3f", "How much red the glow keeps." },
	{ StageFields::Field_StageBloomGreen, "Green", "Stage bloom", Kind::Number, 0.01f, "%.3f", "How much green the glow keeps." },
	{ StageFields::Field_StageBloomBlue, "Blue", "Stage bloom", Kind::Number, 0.01f, "%.3f", "How much blue the glow keeps." },
	{ StageFields::Field_StageBloomBlur, "Blur radius", "Stage bloom", Kind::Number, 0.01f, "%.3f", "How far the glow spreads." },
	{ StageFields::Field_StageBloomTexture, "Texture size", "Stage bloom", Kind::Choice, 0.0f, "",
		"Size of the glow buffer. Smaller is faster.", { 64, 128, 256, 512, 1024 }, 5 },
	{ StageFields::Field_StageBloomOpacity, "Opacity", "Stage bloom", Kind::Number, 0.01f, "%.3f",
		"How much of the glow is laid over the stage." },
	{ StageFields::Field_Fxaa, "FXAA", "Smoothing", Kind::Toggle, 0.0f, "", "Smooths the stage's jagged edges." },
	{ StageFields::Field_FxaaThreshold, "Threshold", "Smoothing", Kind::Number, 0.005f, "%.3f",
		"How sharp an edge has to be to be smoothed." },
	{ StageFields::Field_FxaaStrength, "Strength", "Smoothing", Kind::Number, 0.005f, "%.3f", "How much an edge is smoothed." },
};

static_assert(sizeof(kRows) / sizeof(kRows[0]) == StageFields::Field_COUNT, "every field has a row");

void HoverTip(const char* text)
{
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("%s", text);
}

bool InGroup(const Row& row, const char* group)
{
	return group == nullptr || strcmp(row.group, group) == 0;
}

}

StageFieldsWindow::StageFieldsWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void StageFieldsWindow::Show(int stage, const std::string& name)
{
	m_stage = stage;
	m_title = "Advanced: " + name + "###stagefields";
	m_focus = true;

	Open();
}

void StageFieldsWindow::BeforeDraw()
{
	ImGui::SetNextWindowSize(Ui::Scaled(kWindowWidth, kWindowHeight), ImGuiCond_FirstUseEver);

	if (!m_focus)
		return;

	ImGui::SetNextWindowFocus();
	m_focus = false;
}

void StageFieldsWindow::Draw()
{
	Value value = {};

	if (!StageFields::IsAvailable())
	{
		UiText::Warn("%s", StageFields::StatusText());
		return;
	}

	if (!StageFields::Of(m_stage, StageFields::Field_Scale, value))
	{
		UiText::Muted("The game has not read this stage yet. Restart the game to change it.");
		return;
	}

	UiText::Muted("Saved in this stage's settings.ini. The camera, the fog and the shadows change right away, the rest shows "
		"the next time the stage loads.");

	ImGui::PushItemWidth(Ui::Scaled(kFieldWidth));

	const char* group = "";

	for (int i = 0; i < StageFields::Field_COUNT; ++i)
	{
		if (!InGroup(kRows[i], group))
		{
			if (strcmp(group, "Camera") == 0)
			{
				ImGui::Spacing();
				StageCameraBinds::Draw();
			}

			group = kRows[i].group;
			DrawGroupHeader(group);
		}

		DrawField(i);
	}

	ImGui::PopItemWidth();
	DrawResetAll();
}

bool StageFieldsWindow::Edited(const char* group) const
{
	return std::any_of(std::begin(kRows), std::end(kRows),
		[this, group](const Row& row) { return InGroup(row, group) && StageFields::Edited(m_stage, row.id); });
}

void StageFieldsWindow::Reset(const char* group)
{
	for (const Row& row : kRows)
	{
		if (InGroup(row, group))
			StageFields::Reset(m_stage, row.id);
	}
}

void StageFieldsWindow::DrawGroupHeader(const char* group)
{
	ImGui::PushID(group);
	ImGui::Spacing();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(group);

	const float button = ImGui::CalcTextSize("Reset").x + ImGui::GetStyle().FramePadding.x * 2.0f;

	ImGui::SameLine();
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - button);
	ImGui::BeginDisabled(!Edited(group));

	if (ImGui::SmallButton("Reset"))
		Reset(group);

	ImGui::EndDisabled();
	HoverTip("Puts back the values this stage came with for this part.");

	ImGui::Separator();
	ImGui::PopID();
}

void StageFieldsWindow::DrawField(int index)
{
	const Row& row = kRows[index];
	const StageFields::Range range = StageFields::RangeOf(row.id);
	Value value = {};

	if (!StageFields::Of(m_stage, row.id, value))
		return;

	ImGui::PushID(index);

	switch (row.kind)
	{
	case Kind::Toggle:
	{
		bool on = value.part[0] != 0.0f;

		if (ImGui::Checkbox(row.label, &on))
			StageFields::Set(m_stage, row.id, { { on ? 1.0f : 0.0f } });

		break;
	}
	case Kind::Choice:
		DrawChoice(index, value);
		break;
	case Kind::Number:
		if (ImGui::DragScalarN(row.label, ImGuiDataType_Float, value.part, StageFields::PartsOf(row.id), row.speed, &range.least,
			&range.most, row.format))
		{
			StageFields::Set(m_stage, row.id, value);
		}

		break;
	case Kind::Colour:
		if (ImGui::ColorEdit4(row.label, value.part, ImGuiColorEditFlags_Float))
			StageFields::Set(m_stage, row.id, value);

		break;
	}

	HoverTip(row.help);
	ImGui::PopID();
}

void StageFieldsWindow::DrawChoice(int index, Value& value)
{
	const Row& row = kRows[index];
	const int current = static_cast<int>(value.part[0]);

	char text[16] = {};
	sprintf_s(text, "%d", current);

	if (!ImGui::BeginCombo(row.label, text))
		return;

	for (int i = 0; i < row.choiceCount; ++i)
	{
		const int choice = row.choices[i];
		const bool selected = choice == current;
		sprintf_s(text, "%d", choice);

		if (ImGui::Selectable(text, selected))
			StageFields::Set(m_stage, row.id, { { static_cast<float>(choice) } });

		ComboNav::KeepSelectedInView(selected);
	}

	ImGui::EndCombo();
}

void StageFieldsWindow::DrawResetAll()
{
	ImGui::Spacing();
	ImGui::Separator();
	ImGui::BeginDisabled(!Edited(nullptr));

	if (ImGui::Button("Reset all"))
		Reset(nullptr);

	ImGui::EndDisabled();
	HoverTip("Puts back every value this stage came with.");
}
