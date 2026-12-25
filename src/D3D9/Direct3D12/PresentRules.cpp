#include "D3D9/Direct3D12/PresentRules.h"

namespace {

constexpr unsigned kNoSync = 0;
constexpr unsigned kEveryRefresh = 1;

bool LacksAlpha(D3DFORMAT format)
{
	return format == D3DFMT_UNKNOWN || format == D3DFMT_X8R8G8B8;
}

}

unsigned PresentRules::SyncInterval(DWORD presentationInterval)
{
	switch (presentationInterval)
	{
	case D3DPRESENT_INTERVAL_IMMEDIATE:
		return kNoSync;
	case D3DPRESENT_INTERVAL_TWO:
		return 2;
	case D3DPRESENT_INTERVAL_THREE:
		return 3;
	case D3DPRESENT_INTERVAL_FOUR:
		return 4;
	default:
		return kEveryRefresh;
	}
}

void PresentRules::PrepareWindow(D3DPRESENT_PARAMETERS& parameters)
{
	parameters.Windowed = TRUE;
	parameters.FullScreen_RefreshRateInHz = 0;
}

// D3D9On12's own Present put a dark, edge-like picture in UNI2's window, so an exclusive device, which only that Present
// can show, becomes a window here.
void PresentRules::Prepare(D3DPRESENT_PARAMETERS& parameters)
{
	PrepareWindow(parameters);

	if (LacksAlpha(parameters.BackBufferFormat))
		parameters.BackBufferFormat = D3DFMT_A8R8G8B8;
}

// UNI2 makes its text and menu layers in the format it reads back from here; shown the alpha one, it blurred them.
void PresentRules::ShowGameItsChoices(D3DPRESENT_PARAMETERS& parameters, const D3DPRESENT_PARAMETERS& asked)
{
	parameters.Windowed = asked.Windowed;
	parameters.FullScreen_RefreshRateInHz = asked.FullScreen_RefreshRateInHz;

	if (parameters.BackBufferFormat == D3DFMT_A8R8G8B8 && LacksAlpha(asked.BackBufferFormat))
		parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
}
