#include "Overlay/Panels/StageTuning.h"

#include "Core/interfaces.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Stages/StageColour.h"
#include "Stages/StageEffects.h"
#include "Stages/StageFields.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {

using StageFields::Value;

constexpr float kLabelColumn = 110.0f;
constexpr float kLeastDrag = 60.0f;
constexpr float kMostDrag = 160.0f;
constexpr float kPlacementWidth = 260.0f;
constexpr float kStepPercent = 5.0f;
constexpr float kDragSpeed = 0.5f;
constexpr float kPercent = 100.0f;
constexpr float kLeastBrightness = 25.0f;
constexpr float kMostBrightness = 300.0f;
constexpr float kMostGlow = 400.0f;
constexpr float kLeastSize = 10.0f;
constexpr float kMostSize = 400.0f;
constexpr int kAxes = 3;

struct Placement
{
	StageFields::Id id;
	const char* label;
	float speed;
	float most;
	const char* format;
	const char* help;
};

constexpr Placement kPlacements[] = {
	{ StageFields::Field_Position, "Position", 0.01f, 40.0f, "%.2f", nullptr },
	{ StageFields::Field_Fov, "Field of view", 0.1f, 150.0f, "%.1f",
		"In degrees. Wider shows more scenery around the fight, the fight keeps its size." },
	{ StageFields::Field_Horizon, "Horizon", 0.005f, 2.0f, "%.3f",
		"Slides the view up or down without tilting it. Higher puts the horizon lower." },
	{ StageFields::Field_Tilt, "Tilt", 0.1f, 90.0f, "%.1f", "In degrees. Tips the scenery toward or away from the camera." },
	{ StageFields::Field_Turn, "Turn", 0.1f, 180.0f, "%.1f", "In degrees. Turns the scenery left or right around the fight." },
};

constexpr StageFields::Id kCamera[] = { StageFields::Field_Scale, StageFields::Field_Position, StageFields::Field_Fov,
	StageFields::Field_Horizon, StageFields::Field_Tilt, StageFields::Field_Turn };

float Snapped(float percent, float step)
{
	return (std::max)(0.0f, std::floor((percent + step) / kStepPercent + 0.5f) * kStepPercent);
}

bool StepButton(const char* label, float step, float& percent)
{
	if (!ImGui::Button(label, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
		return false;

	percent = Snapped(percent, step);
	return true;
}

bool Percent(const char* label, float& value, float base, float low, float high, const char* tip)
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::SameLine(Ui::Scaled(kLabelColumn));

	if (base <= 0.0f)
	{
		ImGui::TextDisabled("-");
		return false;
	}

	const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
	float percent = value / base * kPercent;

	ImGui::PushID(label);

	bool changed = StepButton("-", -kStepPercent, percent);

	ImGui::SameLine(0.0f, gap);
	ImGui::SetNextItemWidth(std::clamp(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - gap, Ui::Scaled(kLeastDrag),
		Ui::Scaled(kMostDrag)));
	changed |= ImGui::DragFloat("##value", &percent, kDragSpeed, low, high, "%.0f%%");

	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("%s\n\n100%% is this stage's default. Drag, use - and +, or double click to type any value.", tip);
	}

	ImGui::SameLine(0.0f, gap);
	changed |= StepButton("+", kStepPercent, percent);

	ImGui::PopID();

	if (changed)
		value = base * (std::max)(0.0f, percent) / kPercent;

	return changed;
}

void DrawBrightness(int stage, float brightness)
{
	if (Percent("Brightness", brightness, StageColour::kShipped, kLeastBrightness, kMostBrightness, "How bright the whole stage is."))
		StageColour::SetBrightness(stage, brightness);
}

void DrawGlow(int stage, float glow)
{
	ImGui::BeginDisabled(!StageEffects::GlowAvailable());

	if (Percent("Glow", glow, StageColour::kShipped, 0.0f, kMostGlow, "How strong the glowing parts are: lamps, glows, flares and "
		"light beams. The rest of the stage keeps its brightness."))
	{
		StageColour::SetGlow(stage, glow);
	}

	ImGui::EndDisabled();
}

void DrawSize(int stage)
{
	Value scale = {};
	Value shipped = {};

	if (!StageFields::Of(stage, StageFields::Field_Scale, scale) || !StageFields::Shipped(stage, StageFields::Field_Scale, shipped))
		return;

	const float was = scale.part[0];
	float size = was;

	if (!Percent("Size", size, shipped.part[0], kLeastSize, kMostSize,
		"How big the scenery is around the fight. A bigger stage makes the fighters look smaller."))
	{
		return;
	}

	for (int i = 0; i < kAxes; ++i)
		scale.part[i] = was > 0.0f ? scale.part[i] * size / was : shipped.part[i] * size / shipped.part[0];

	StageFields::Set(stage, StageFields::Field_Scale, scale);
}

bool CameraEdited(int stage)
{
	return std::any_of(std::begin(kCamera), std::end(kCamera), [stage](StageFields::Id id) { return StageFields::Edited(stage, id); });
}

void ResetCamera(int stage)
{
	for (StageFields::Id id : kCamera)
		StageFields::Reset(stage, id);
}

}

void StageTuning::DrawColourAndSize(int stage)
{
	ImGui::SeparatorText("Colour and size");

	const StageColour::Colour colour = StageColour::Of(stage);

	if (StageEffects::IsAvailable())
	{
		bool custom = !colour.off;

		if (ImGui::Checkbox("Use custom colour", &custom))
			StageColour::SetOff(stage, !custom);

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Untick to show this stage in the game's colour, without the mod's Brightness or Glow. Your "
				"values are kept for when you tick it again.");

		ImGui::BeginDisabled(colour.off);
		DrawBrightness(stage, colour.brightness);
		DrawGlow(stage, colour.glow);
		ImGui::EndDisabled();
	}
	else
	{
		UiText::Warn("%s", StageEffects::StatusText());
	}

	DrawSize(stage);
}

void StageTuning::DrawDefault(int stage)
{
	const bool moved = CameraEdited(stage);

	ImGui::BeginDisabled(!moved && !StageColour::Edited(stage));

	if (ImGui::SmallButton("Default"))
	{
		StageColour::Forget(stage);
		ResetCamera(stage);
	}

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Puts back this stage's brightness, glow, size, position and camera.");
}

void StageTuning::DrawPlacement(int stage)
{
	Value value = {};

	if (!g_settings.advancedStages || stage < 0 || !StageFields::Of(stage, StageFields::Field_Position, value) ||
		!ImGui::CollapsingHeader("Stage position and camera"))
	{
		return;
	}

	UiText::Muted("Moves the scenery and the camera for this stage only. The fighters stay where they are. Size is in the "
		"stage's details.");

	ImGui::PushItemWidth(Ui::Scaled(kPlacementWidth));

	for (const Placement& placement : kPlacements)
	{
		if (!StageFields::Of(stage, placement.id, value))
			continue;

		const float least = (std::max)(StageFields::RangeOf(placement.id).least, -placement.most);

		if (ImGui::DragScalarN(placement.label, ImGuiDataType_Float, value.part, StageFields::PartsOf(placement.id),
			placement.speed, &least, &placement.most, placement.format))
		{
			StageFields::Set(stage, placement.id, value);
		}

		if (placement.help != nullptr && ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", placement.help);
	}

	ImGui::PopItemWidth();

	ImGui::BeginDisabled(!CameraEdited(stage));

	if (ImGui::Button("Reset##placement"))
		ResetCamera(stage);

	ImGui::EndDisabled();
}
