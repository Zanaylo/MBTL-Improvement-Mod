#include "Replay/ReplayModule.h"

#include "D3D9/DeviceHooks.h"
#include "Overlay/Debug/DebugSection.h"
#include "Replay/ReplayAutoSave.h"
#include "Replay/ReplayDebugSection.h"
#include "Replay/ReplayFiles.h"
#include "Replay/ReplayLauncher.h"
#include "Replay/ReplayListMap.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayTakeover.h"
#include "Replay/ReplayTransport.h"
#include "Replay/TakeoverPauseMenu.h"
#include "Training/FrameStepper.h"

namespace {

ReplayDebugSection g_debug;

}

void ReplayModule::Install()
{
	ReplayMap::Initialize();
	ReplayTransport::Install();
	ReplayTakeover::Install();
	TakeoverPauseMenu::Install();

	ReplayListMap::Initialize();
	ReplayAutoSave::Install();
	ReplayLauncher::Install();
	ReplayFiles::Install();

	FrameStepper::AddTickListener(ReplayTakeover::TickListener());
	DeviceHooks::AddListener(ReplayTakeover::SceneListener());
	DebugSections::Add(&g_debug);
}
