#pragma once

#include "Network/NetcodeChoice.h"
#include "Overlay/Window/IWindow.h"

class NetplayWindow : public IWindow
{
public:
	NetplayWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags = 0);

protected:
	void BeforeDraw() override;
	void Draw() override;

private:
	void DrawRollbackTab();
	void DrawNetcodeTab();
	void DrawRoomTab();
	void DrawNetworkLogTab();
	void DrawOpponentsTab();

	void DrawRollbackNumbers();
	void DrawRollbackPlots();
	void DrawStartCapture();
	void DrawMatchConnect();

	void DrawInputDelay();
	void DrawVersusCatchUp();
	void DrawUnreliableInputs();
	void DrawStandbyRecovery();
	void DrawNetcodeStatus();
	bool DrawNetcodeOptions();

	void DrawMods();
	void DrawConnection();

	NetcodeChoice::Values m_running = NetcodeChoice::FromSettings();
	NetcodeChoice::Values m_netcode = m_running;
};
