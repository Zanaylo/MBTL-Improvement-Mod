#include "Addons/AddonModule.h"

#include "Addons/AddonHostTable.h"
#include "Addons/AddonManager.h"
#include "Core/interfaces.h"
#include "D3D9/DeviceListener.h"
#include "Overlay/Hud/HudCanvas.h"
#include "Training/GameState.h"

namespace {

void DrawHud(IDirect3DDevice9* device)
{
	if (g_settings.streamerMode || !AddonHostTable::HasHud() || !GameState::IsBattleRunning())
		return;

	const HudCanvas canvas(device);

	if (canvas)
		AddonHostTable::RunHud(canvas);
}

class ListenerImpl final : public IDeviceListener
{
public:
	// The mod installs inside DllMain, where loading another DLL can deadlock on the loader lock.
	void OnPresent(IDirect3DDevice9* device) override
	{
		AddonManager::Initialize();
		AddonHostTable::RunFrame();
		DrawHud(device);
	}
};

ListenerImpl g_listener;

}

IDeviceListener* AddonModule::Listener()
{
	return &g_listener;
}

void AddonModule::Shutdown()
{
	AddonManager::Shutdown();
}
