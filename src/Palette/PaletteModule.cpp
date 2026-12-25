#include "Palette/PaletteModule.h"

#include "D3D9/DeviceHooks.h"
#include "Network/PaletteShare.h"
#include "Palette/DotFaces.h"
#include "Palette/EffectPaint.h"
#include "Palette/MatchColourLog.h"
#include "Palette/MatchingChibis.h"
#include "Palette/MenuChibis.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteControl.h"
#include "Palette/PalettePaint.h"
#include "Palette/RoomChibis.h"
#include "Palette/SearchChibis.h"

namespace {

class PaletteListener final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override
	{
		PaletteControl::OnFrame();
		PaletteChoice::OnFrame();
		PaletteShare::OnFrame();
		PalettePaint::OnFrame();
		RoomChibis::OnFrame();
		MenuChibis::OnFrame();
		MatchingChibis::OnFrame();
		EffectPaint::OnFrame();
		MatchColourLog::OnFrame();
	}
};

PaletteListener g_listener;

}

void PaletteModule::Install()
{
	RoomChibis::Install();
	MenuChibis::Install();
	MatchingChibis::Install();
	DotFaces::Install();
	SearchChibis::Install();
	DeviceHooks::AddListener(&g_listener);
}
