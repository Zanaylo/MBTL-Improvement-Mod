#include "Overlay/Window/HitboxLegendWindow.h"

#include "Overlay/Guides/GuideImGui.h"
#include "Overlay/Guides/HitboxLegend.h"
#include "Overlay/UiScale.h"

#include <cfloat>

HitboxLegendWindow::HitboxLegendWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void HitboxLegendWindow::BeforeDraw()
{
	ImGui::SetNextWindowSize(ImVec2(Ui::Scaled(520.0f), Ui::Scaled(440.0f)), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(ImVec2(Ui::Scaled(360.0f), Ui::Scaled(220.0f)), ImVec2(FLT_MAX, FLT_MAX));
}

void HitboxLegendWindow::Draw()
{
	GuideImGui::Draw(HitboxLegend::Get(), GuideImGui::Layout_List);
}
