#pragma once

#include "Overlay/Window/AddonsPanel.h"
#include "Overlay/Window/IWindow.h"

class AddonsWindow : public IWindow
{
public:
	AddonsWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags = 0);

protected:
	void BeforeDraw() override;
	void Draw() override;

private:
	AddonsPanel m_panel;
};
