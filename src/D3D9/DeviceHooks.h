#pragma once

#include "D3D9/DeviceListener.h"
#include "D3D9/DrawFilter.h"

#include <d3d9.h>

namespace DeviceHooks
{
	void AddListener(IDeviceListener* listener);
	void AddFilter(IDrawFilter* filter);
	void SetPresentSkip(bool (*source)());

	bool Install(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& parameters, HWND window);
	bool IsInstalled();
	void SetGameFullscreen(bool fullscreen);
	bool IsFullscreen();
	void SetGameBackBufferFormat(D3DFORMAT format);
	D3DFORMAT GameBackBufferFormat();

	IDirect3DDevice9* Device();
	HWND Window();
	const D3DPRESENT_PARAMETERS& GetPresentParameters();

	unsigned long PresentCount();
	float OverlayScale();
}
