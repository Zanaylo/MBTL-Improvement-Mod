#include "Replay/ReplayModule.h"

#include "D3D9/DeviceHooks.h"
#include "Overlay/Debug/DebugSection.h"
#include "Replay/ReplayDebugSection.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayTakeover.h"
#include "Replay/TakeoverPauseMenu.h"
#include "Training/FrameStepper.h"

namespace {

ReplayDebugSection g_debug;

}

void ReplayModule::Install()
{
	ReplayMap::Initialize();
	ReplayTakeover::Install();
	TakeoverPauseMenu::Install();

	FrameStepper::AddTickListener(ReplayTakeover::TickListener());
	DeviceHooks::AddListener(ReplayTakeover::SceneListener());
	DebugSections::Add(&g_debug);
}
