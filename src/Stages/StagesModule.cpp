#include "Stages/StagesModule.h"

#include "Core/logger.h"
#include "D3D9/DeviceHooks.h"
#include "Overlay/Debug/DebugSection.h"
#include "Stages/CharacterLight.h"
#include "Stages/HiddenStages.h"
#include "Stages/StageBloom.h"
#include "Stages/StageCards.h"
#include "Stages/StageColour.h"
#include "Stages/StageEffects.h"
#include "Stages/StageFields.h"
#include "Stages/StageIcons.h"
#include "Stages/StageImport.h"
#include "Stages/StageLibrary.h"
#include "Stages/StageOnline.h"
#include "Stages/StageOverlays.h"
#include "Stages/StagePictures.h"
#include "Stages/StageSettings.h"
#include "Stages/StageThumbs.h"
#include "Stages/CurrentStage.h"
#include "Stages/StageTint.h"
#include "Stages/StagesDebugSection.h"
#include "Training/FrameStepper.h"

namespace {

class FinishListener : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override
	{
		StageImport::Update();
		StageOnline::OnFrame();
		StageColour::Update();
		StageSettings::Update();
	}
};

FinishListener g_listener;
StagesDebugSection g_debug;

}

void StagesModule::Install()
{
	HiddenStages::Load();
	StageCards::Install();
	StageLibrary::Load();
	StageIcons::Refresh();
	StageOverlays::Register();
	StageThumbs::Register();
	StagePictures::Register();
	StageBloom::Install();
	CharacterLight::Install();
	CurrentStage::Install();
	StageTint::Install();
	StageFields::Install();
	StageEffects::Install();

	FrameStepper::AddTickListener(StageTint::Listener());
	DeviceHooks::AddListener(&g_listener);
	DebugSections::Add(&g_debug);

	LOG("StagesModule: %d stage(s) installed, the stage list is extended when the game reads it", StageLibrary::Count());
}
