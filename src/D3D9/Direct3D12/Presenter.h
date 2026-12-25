#pragma once

#include <Windows.h>
#include <d3d9.h>

#include <string>

namespace Presenter
{
	bool ShowsInWindow();
	void Prepare(D3DPRESENT_PARAMETERS& parameters);
	void ShowGameItsChoices(D3DPRESENT_PARAMETERS& parameters, const D3DPRESENT_PARAMETERS& asked);
	void CoverMonitor(HWND window);

	bool Present(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& parameters, HWND window);
	void OnDeviceLost();

	void SetPrediction(bool wanted);
	bool PredictionFailed();
	bool ScreenOutrunsTicks();
	int RefreshRate();
	long PredictedCount();

	const char* StatusText();
	std::string StatsText();
}
