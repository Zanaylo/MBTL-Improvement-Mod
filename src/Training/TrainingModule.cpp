#include "Training/TrainingModule.h"

#include "D3D9/DeviceHooks.h"
#include "Game/GameSound.h"
#include "Game/MainMenuLayout.h"
#include "Game/Menus/ButtonPrompts.h"
#include "Overlay/Debug/DebugSection.h"
#include "Overlay/Native/ReversalMenuItems.h"
#include "Overlay/Native/SaveStateMenuItems.h"
#include "Overlay/Native/TrainingMenuItems.h"
#include "Training/BattleHud.h"
#include "Training/BattleMap.h"
#include "Training/CharacterDraw.h"
#include "Training/CutInDraw.h"
#include "Training/Dummy/DummyRecorder.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/Dummy/ReversalDelay.h"
#include "Training/Dummy/TrainingInputMap.h"
#include "Training/FrameMeter.h"
#include "Training/FrameStepper.h"
#include "Training/FrozenFrameListener.h"
#include "Training/QuickTraining.h"
#include "Training/RapidBeat/RapidBeat.h"
#include "Training/SaveStates/TrainingSaveStates.h"
#include "Training/TrainingDebugSection.h"

namespace {

FrozenFrameListener g_frozenFrame;
TrainingDebugSection g_debug;

}

void TrainingModule::Install()
{
	BattleMap::Initialize();
	TrainingInputMap::Initialize();
	PlayerControl::Initialize();
	DummyRecorder::Install();
	GameSound::Install();
	TrainingSaveStates::Install();
	TrainingMenuItems::Install();
	SaveStateMenuItems::Install();
	ReversalMenuItems::Install();
	QuickTraining::Install();
	MainMenuLayout::Install();
	ButtonPrompts::Install();
	FrameStepper::Initialize();
	FrameStepper::AddTickListener(FrameMeter::Listener());
	ReversalDelay::Install();
	RapidBeat::Install();
	BattleHud::Install();
	CharacterDraw::Install();
	CutInDraw::Install();

	DeviceHooks::AddListener(&g_frozenFrame);
	DebugSections::Add(&g_debug);
}
