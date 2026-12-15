#pragma once

#include "Overlay/Panels/MusicPanel.h"
#include "Overlay/Window/IWindow.h"

class MusicWindow : public IWindow
{
public:
	MusicWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags = 0);

protected:
	void BeforeDraw() override;
	void Draw() override;
	void OnClosed() override;

private:
	MusicPanel m_panel;
};
