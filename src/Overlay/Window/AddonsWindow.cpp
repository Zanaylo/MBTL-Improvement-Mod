#include "Overlay/Window/AddonsWindow.h"

#include "Overlay/UiScale.h"

AddonsWindow::AddonsWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void AddonsWindow::BeforeDraw()
{
	ImGui::SetNextWindowSize(Ui::Scaled(560.0f, 460.0f), ImGuiCond_FirstUseEver);
}

void AddonsWindow::Draw()
{
	m_panel.Draw();
}
