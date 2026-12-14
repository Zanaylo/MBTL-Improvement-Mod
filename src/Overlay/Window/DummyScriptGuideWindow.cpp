#include "Overlay/Window/DummyScriptGuideWindow.h"

#include "Overlay/UiScale.h"

#include <imgui.h>

namespace {

void Step(const char* notation, const char* meaning)
{
	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::TextUnformatted(notation);
	ImGui::TableNextColumn();
	ImGui::TextUnformatted(meaning);
}

}

DummyScriptGuideWindow::DummyScriptGuideWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void DummyScriptGuideWindow::BeforeDraw()
{
	const ImGuiViewport* const viewport = ImGui::GetMainViewport();
	const float maxWidth = viewport->WorkSize.x;
	const float maxHeight = viewport->WorkSize.y;

	const float width = maxWidth * 0.46f < 460.0f ? maxWidth : maxWidth * 0.46f;
	const float height = maxHeight * 0.70f < 320.0f ? maxHeight : maxHeight * 0.70f;

	ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(Ui::Scaled(380.0f, 240.0f), ImVec2(maxWidth, maxHeight));
}

void DummyScriptGuideWindow::Draw()
{
	ImGui::SeparatorText("What this is");
	ImGui::TextWrapped("Type what a character should do instead of recording it. There is a tab for "
		"each side, each with a separate script, and Play runs it one step per frame.");

	ImGui::Spacing();
	ImGui::SeparatorText("The notation");
	ImGui::TextWrapped("One step per line. Anything after a step on the same line is ignored, so notes are free.");

	ImGui::Spacing();

	if (ImGui::BeginTable("##steps", 2, ImGuiTableFlags_SizingFixedFit))
	{
		ImGui::TableSetupColumn("Step", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(90.0f));
		ImGui::TableSetupColumn("Meaning", ImGuiTableColumnFlags_WidthStretch);

		Step("W12", "Wait twelve frames, holding whatever is held.");
		Step("[4]", "Hold back. Stays held until released.");
		Step("]4[", "Release it.");
		Step("[A]  ]A[", "The same for a button.");
		Step("4B", "Back and B together, for one frame.");
		Step("5A", "Neutral and A. 5 is neutral, as on a numpad.");
		Step("236C", "A motion, one frame per direction, then C.");
		Step("2A+B", "Down with A and B together, for one frame.");

		ImGui::EndTable();
	}

	ImGui::Spacing();
	ImGui::TextWrapped("Directions are numpad numbers from the character's point of view: 4 is back, "
		"6 is forward, and they swap when the sides swap. Buttons are A, B, C and D.");

	ImGui::Spacing();
	ImGui::SeparatorText("An example");
	ImGui::TextUnformatted("W12\n[4]\nW30\n]4[\n236C");
	ImGui::TextWrapped("Wait twelve frames, hold back for thirty, let go, then quarter-circle C.");

	ImGui::Spacing();
	ImGui::SeparatorText("One tab per side");
	ImGui::TextWrapped("Each side has a separate script, name and saved list. The two run independently, "
		"so start both and a whole scenario plays out.");

	ImGui::Spacing();
	ImGui::BulletText("Play: runs the script on that side.");
	ImGui::BulletText("Save: keeps it under that side's character, by the name in the box.");
	ImGui::BulletText("The list: the scripts saved for that side's character.");
	ImGui::BulletText("Delete: removes the one picked in the list.");

	ImGui::Spacing();
	ImGui::TextWrapped("P2 also has a Slot (1-5), with Write to slot and Read from slot. Use Write to slot "
		"when you want MBTL's own playback menu options (repeat, random, reversal). P1's Play runs through "
		"Player Control directly.");
}
