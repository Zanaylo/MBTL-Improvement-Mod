#pragma once

#include <d3d9.h>

namespace D3D9LowLatency
{
	void OnDeviceReady(IDirect3DDevice9* device);
	void OnDeviceLost();
	void AfterPresent(IDirect3DDevice9* device);

	bool IsActive();
	bool GaveUp();
	double LastWaitMs();
}
