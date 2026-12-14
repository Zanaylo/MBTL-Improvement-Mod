#pragma once

#include "D3D9/DeviceListener.h"

namespace ProrationHud
{
	IDeviceListener* Listener();

	bool IsVisible();
	void SetVisible(bool visible);
}
