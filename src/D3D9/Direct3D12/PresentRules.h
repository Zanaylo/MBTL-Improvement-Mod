#pragma once

#include <Windows.h>
#include <d3d9.h>

namespace PresentRules
{
	unsigned SyncInterval(DWORD presentationInterval);

	void PrepareWindow(D3DPRESENT_PARAMETERS& parameters);
	void Prepare(D3DPRESENT_PARAMETERS& parameters);
	void ShowGameItsChoices(D3DPRESENT_PARAMETERS& parameters, const D3DPRESENT_PARAMETERS& asked);
}
