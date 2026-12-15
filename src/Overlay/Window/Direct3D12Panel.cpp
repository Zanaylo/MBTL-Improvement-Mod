#include "Overlay/Window/Direct3D12Panel.h"

#include "D3D9/Direct3D12/Direct3D12.h"
#include "D3D9/Direct3D12/Presenter.h"
#include "Overlay/UiText.h"

#include <imgui.h>

using UiText::Help;
using UiText::Muted;

void Direct3D12Panel::Draw()
{
	ImGui::Spacing();
	ImGui::SeparatorText("Renderer");

	const bool chosen = Direct3D12::IsChosen();

	if (ImGui::RadioButton("Direct3D 9 (the game's own)", !chosen))
		Direct3D12::Choose(false);

	if (ImGui::RadioButton("Direct3D 12 (test)", chosen))
		Direct3D12::Choose(true);

	Help("Direct3D 12 runs the game on the mod's own device and shows each frame from a separate thread, so in a "
		"borderless window Windows can skip its compositor. Fullscreen becomes a borderless window. A DXVK or "
		"dgVoodoo d3d9.dll is not used while this is on.\n\nRestart the game to apply. Game default: Direct3D 9.");

	if (chosen != Direct3D12::IsRunning())
		Muted("Restart the game to apply.");

	Muted("%s", Direct3D12::StatusText());

	if (!Direct3D12::IsRunning())
		return;

	ImGui::SeparatorText("Active now");
	Muted("%s", Presenter::StatusText());
	Muted("%s", Presenter::StatsText().c_str());
}
