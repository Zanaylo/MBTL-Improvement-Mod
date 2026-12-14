#include "Overlay/ComboNav.h"

#include <imgui.h>

int ComboNav::WheelSteps()
{
	if (!ImGui::IsItemHovered())
		return 0;

	ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

	const float wheel = ImGui::GetIO().MouseWheel;

	if (wheel > 0.0f)
		return -1;

	if (wheel < 0.0f)
		return 1;

	return 0;
}

int ComboNav::WheelTarget(int current, int count)
{
	if (count <= 0)
		return current;

	const int steps = WheelSteps();
	if (steps == 0)
		return current;

	const int target = current + steps;
	if (target < 0)
		return 0;
	if (target >= count)
		return count - 1;
	return target;
}

void ComboNav::KeepSelectedInView(bool selected)
{
	if (!selected)
		return;

	ImGui::SetItemDefaultFocus();

	if (ImGui::IsWindowAppearing())
		ImGui::SetScrollHereY(0.5f);
}
