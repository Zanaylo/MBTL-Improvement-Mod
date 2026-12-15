#pragma once

#include <Windows.h>
#include <d3d9.h>

#include <string>

namespace Presenter
{
	void Prepare(D3DPRESENT_PARAMETERS& parameters);
	void ShowGameItsChoices(D3DPRESENT_PARAMETERS& parameters, const D3DPRESENT_PARAMETERS& asked);
	void CoverMonitor(HWND window);

	bool Present(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& parameters, HWND window);
	void OnDeviceLost();

	const char* StatusText();
	std::string StatsText();
}
