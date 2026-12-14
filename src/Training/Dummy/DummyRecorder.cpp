#include "Training/Dummy/DummyRecorder.h"

#include "Core/logger.h"
#include "Hooks/HookManager.h"
#include "Overlay/FrameMeterHud.h"
#include "Training/Dummy/TrainingInputMap.h"
#include "Training/FrameMeter.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"

namespace {

using StartRecording_t = void(__fastcall*)(int slot, int playerSide);

constexpr int kRestartDebounceFrames = 20;

StartRecording_t g_startRecordingOriginal = nullptr;
bool g_installed = false;

bool g_hasPending = false;
bool g_replaying = false;
int g_pendingSlot = 0;
int g_pendingSide = 0;
int g_leadInRemaining = 0;
int g_leadInLength = 0;

bool g_hasFrameCounter = false;
uint32_t g_lastFrameCounter = 0;
int g_restartDebounce = 0;
uint64_t g_restartCount = 0;

void TrackRestart()
{
	if (!GameState::AllowsTrainingTools())
	{
		g_hasFrameCounter = false;
		g_restartDebounce = 0;
		return;
	}

	const uint32_t counter = GameState::FrameCounter();
	if (g_restartDebounce > 0)
		--g_restartDebounce;

	const uint32_t previous = g_lastFrameCounter;
	const bool had = g_hasFrameCounter;

	g_hasFrameCounter = true;
	g_lastFrameCounter = counter;

	if (!had || counter >= previous || g_restartDebounce > 0)
		return;

	g_restartDebounce = kRestartDebounceFrames;
	++g_restartCount;
}

void __fastcall HookedStartRecording(int slot, int playerSide)
{
	if (g_replaying || !GameState::AllowsTrainingTools() || !FrameMeter::GetAutoPause().onDummyRecord)
	{
		g_startRecordingOriginal(slot, playerSide);
		return;
	}

	const FrameMeter::AutoPauseConfig config = FrameMeter::GetAutoPause();
	const int frames = config.resumeDelayFrames;

	g_startRecordingOriginal(slot, playerSide);

	if (frames <= 0)
		return;

	g_pendingSlot = slot;
	g_pendingSide = playerSide;

	if (config.leadInMode == FrameMeter::LeadIn_Still)
		FrameStepper::FreezeFor(frames, FrameStepper::FreezeMode::TickSuppress);

	g_hasPending = true;
	g_leadInLength = frames;
	g_leadInRemaining = frames;
}

}

bool DummyRecorder::Install()
{
	if (g_installed)
		return true;

	uint8_t* const target = TrainingInputMap::Addresses().startRecording;
	if (target == nullptr)
		return false;

	if (!HookManager::CreateAndEnableHook(target, reinterpret_cast<void*>(&HookedStartRecording),
		reinterpret_cast<void**>(&g_startRecordingOriginal), "DummyRecorder::StartRecording"))
	{
		LOG("DummyRecorder: could not hook StartRecording");
		return false;
	}

	FrameMeterHud::SetLeadInProvider(&DummyRecorder::GetLeadInRemaining, &DummyRecorder::GetLeadInLength);
	g_installed = true;
	LOG("DummyRecorder: hooked StartRecording at 0x%p", target);
	return true;
}

bool DummyRecorder::IsInstalled()
{
	return g_installed;
}

void DummyRecorder::Update()
{
	TrackRestart();

	if (!g_hasPending)
		return;

	if (!GameState::AllowsTrainingTools())
	{
		g_hasPending = false;
		g_leadInRemaining = 0;
		return;
	}

	if (g_leadInRemaining > 0)
		--g_leadInRemaining;

	if (g_leadInRemaining <= 0)
	{
		g_hasPending = false;
		g_replaying = true;
		g_startRecordingOriginal(g_pendingSlot, g_pendingSide);
		g_replaying = false;
	}
}

int DummyRecorder::GetLeadInRemaining()
{
	return g_hasPending ? g_leadInRemaining : 0;
}

int DummyRecorder::GetLeadInLength()
{
	return g_hasPending ? g_leadInLength : 0;
}

uint64_t DummyRecorder::GetRestartCount()
{
	return g_restartCount;
}
