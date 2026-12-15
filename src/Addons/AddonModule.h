#pragma once

class IDeviceListener;

namespace AddonModule
{
	IDeviceListener* Listener();
	void Shutdown();
}
