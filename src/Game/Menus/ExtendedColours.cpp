#include "Game/Menus/ExtendedColours.h"

#include "D3D9/DeviceHooks.h"
#include "Game/Menus/ColourPicker.h"
#include "Game/Menus/ColourSelectMap.h"
#include "Game/Menus/ColourWindow.h"

namespace {

class PickerListener final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override
	{
		ColourPicker::OnFrame();
	}
};

PickerListener g_listener;
bool g_installed = false;

}

void ExtendedColours::Install()
{
	if (!ColourSelectMap::Initialize() || !ColourWindow::Install() || !ColourPicker::Install())
		return;

	g_installed = true;
	DeviceHooks::AddListener(&g_listener);
}

bool ExtendedColours::IsAvailable()
{
	return g_installed;
}
