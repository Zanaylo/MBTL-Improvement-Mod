#include "Overlay/Panels/ReversalControls.h"

#include "Overlay/ComboNav.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Training/Dummy/ReversalDelay.h"

#include <imgui.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr float kMoveWidth = 240.0f;
constexpr float kDelayWidth = 120.0f;
constexpr int kNoMove = 0;
constexpr const char* kDefault = "Default";
constexpr const char* kUnknown = "Unknown move";

using Moves = std::vector<ReversalDelay::Move>;

const Moves& ShownMoves()
{
	static Moves s_moves;
	static int s_lastFrame = -1;

	const int frame = ImGui::GetFrameCount();
	if (s_moves.empty() || frame != s_lastFrame + 1)
		s_moves = ReversalDelay::DummyMoves();

	s_lastFrame = frame;
	return s_moves;
}

int IndexOf(const Moves& moves, int id)
{
	for (size_t i = 0; i < moves.size(); ++i)
	{
		if (moves[i].id == id)
			return static_cast<int>(i);
	}

	return -1;
}

const char* NameOf(const Moves& moves, int id)
{
	if (id == kNoMove)
		return kDefault;

	const int index = IndexOf(moves, id);
	return index < 0 ? kUnknown : moves[index].name.c_str();
}

bool DrawEnabled(int move, bool& enabled)
{
	bool shown = enabled && move != kNoMove;

	ImGui::BeginDisabled(move == kNoMove);
	const bool changed = ImGui::Checkbox("##enabled", &shown);
	ImGui::EndDisabled();

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Only checked actions are used.");

	ImGui::SameLine();
	if (changed)
		enabled = shown;

	return changed;
}

bool DrawDelay(int& delay)
{
	Ui::SetItemWidth(kDelayWidth);
	const bool changed = ImGui::SliderInt("##delay", &delay, 0, ReversalList::kMaxDelay, "%dF", ImGuiSliderFlags_AlwaysClamp);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Frames the dummy waits before the action. Game default: 0F.");

	return changed;
}

bool DrawMove(const Moves& moves, int& move)
{
	const int count = static_cast<int>(moves.size()) + 1;
	const int before = IndexOf(moves, move) + 1;
	int choice = before;

	Ui::SetItemWidth(kMoveWidth);
	if (ImGui::BeginCombo("##move", NameOf(moves, move)))
	{
		for (int i = 0; i < count; ++i)
		{
			ImGui::PushID(i);
			if (ImGui::Selectable(i == 0 ? kDefault : moves[i - 1].name.c_str(), i == before))
				choice = i;
			ComboNav::KeepSelectedInView(i == before);
			ImGui::PopID();
		}

		ImGui::EndCombo();
	}
	else
	{
		choice = ComboNav::WheelTarget(choice, count);
	}

	if (choice < 0 || choice == before)
		return false;

	move = choice == 0 ? kNoMove : moves[choice - 1].id;
	return true;
}

bool DrawHitList(const Moves& moves, ReversalSetup& setup)
{
	bool changed = false;
	ImGui::SeparatorText("On Hit");
	UiText::Muted("Pick these actions in the game's training menu.");

	for (int slot = 0; slot < ReversalList::kSlots; ++slot)
	{
		ImGui::PushID(slot);
		const int move = ReversalDelay::HitMove(slot);
		changed |= DrawEnabled(move, setup.hitEnabled[slot]);
		changed |= DrawDelay(setup.hitDelays[slot]);
		ImGui::SameLine();
		ImGui::Text("%d. %s", slot + 1, NameOf(moves, move));
		ImGui::PopID();
	}

	return changed;
}

bool DrawBlockList(const Moves& moves, ReversalSetup& setup)
{
	ImGui::SeparatorText("On Block");
	bool changed = false;

	for (int slot = 0; slot < ReversalList::kSlots; ++slot)
	{
		ReversalEntry& entry = setup.block.entries[slot];
		ImGui::PushID(slot);
		changed |= DrawEnabled(entry.move, entry.enabled);
		changed |= DrawDelay(entry.delay);
		ImGui::SameLine();

		if (DrawMove(moves, entry.move))
		{
			entry.enabled = true;
			changed = true;
		}

		ImGui::PopID();
	}

	return changed;
}

}

void ReversalControls::Draw()
{
	const Moves& moves = ShownMoves();
	ReversalSetup setup = ReversalDelay::Current();

	ImGui::PushID("hit");
	bool changed = DrawHitList(moves, setup);
	ImGui::PopID();

	ImGui::PushID("block");
	changed |= DrawBlockList(moves, setup);
	ImGui::PopID();

	if (changed)
		ReversalDelay::Change(setup);
}
