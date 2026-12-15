#include "Training/FrameStepper.h"

#include "Core/Profiler.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Training/BattleMap.h"
#include "Training/Dummy/DummyRecorder.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/FrameMeter.h"
#include "Training/GameState.h"
#include "Training/StopTime.h"

#include <windows.h>

#include <cstring>
#include <vector>

namespace {

using BattleUpdate_t = int(__fastcall*)(uint8_t*);

constexpr int kDefaultStopTimeFrames = 120;
constexpr int kDefaultRefreshTicks = 60;

BattleUpdate_t oBattleUpdate = nullptr;

bool g_hooked = false;
bool g_paused = false;
int g_manualResumeDelay = 0;
int g_pendingResumeDelay = 0;
int g_resumeCountdown = 0;
int g_stepSize = 1;
bool g_repaintRequested = false;

FrameStepper::FreezeMode g_mode = FrameStepper::FreezeMode::TickSuppress;
bool g_overrideModeActive = false;
FrameStepper::FreezeMode g_overrideMode = FrameStepper::FreezeMode::TickSuppress;

int g_ticksSinceApply = kDefaultRefreshTicks;
bool g_stopTimeHeld = false;

volatile LONG g_pendingSteps = 0;
volatile LONG g_stepped = 0;
volatile LONG64 g_calls = 0;
volatile LONG64 g_suppressed = 0;
char g_status[160] = "not set up yet";
std::vector<ITickListener*> g_tickListeners;

void ReleaseStopTime()
{
	if (!g_stopTimeHeld)
		return;

	StopTime::ApplyAll(0);
	g_stopTimeHeld = false;
}

void ForgetPause()
{
	g_paused = false;
	g_overrideModeActive = false;
	g_resumeCountdown = 0;
	g_pendingResumeDelay = 0;
	g_stopTimeHeld = false;
	InterlockedExchange(&g_pendingSteps, 0);
}

bool TakeStep()
{
	for (;;)
	{
		const LONG pending = InterlockedCompareExchange(&g_pendingSteps, 0, 0);

		if (pending <= 0)
			return false;

		if (InterlockedCompareExchange(&g_pendingSteps, pending - 1, pending) == pending)
			return true;
	}
}

int Simulate(uint8_t* flags)
{
	int result = 0;

	for (ITickListener* listener : g_tickListeners)
		listener->BeforeBattleTick();

	{
		Profiler::Scope scope(Profiler::Section_TickGame);
		result = oBattleUpdate(flags);
	}

	for (ITickListener* listener : g_tickListeners)
		listener->OnBattleTick();

	Profiler::EndTickFrame();
	return result;
}

int FreezeTick(uint8_t* flags)
{
	namespace Battle = GameOffsets::Battle;

	const uint8_t sim = flags[Battle::kSimFlag];
	const uint8_t first = flags[Battle::kFirstFlag];

	flags[Battle::kSimFlag] = 0;

	if (g_settings.replayFrozenFrame)
		flags[Battle::kFirstFlag] = 0;

	InterlockedIncrement64(&g_suppressed);
	const int result = oBattleUpdate(flags);

	flags[Battle::kSimFlag] = sim;
	flags[Battle::kFirstFlag] = first;
	return result;
}

int __fastcall HookedBattleUpdate(uint8_t* flags)
{
	InterlockedIncrement64(&g_calls);
	GameState::NoteBattleStep();

	if (flags == nullptr || flags[GameOffsets::Battle::kSimFlag] == 0)
		return oBattleUpdate(flags);

	const bool allowed = GameState::AllowsTrainingTools();
	if (allowed)
		StopTime::ServiceRequest();
	else
		ForgetPause();

	DummyRecorder::Update();
	PlayerControl::OnFrameUpdate();

	if (g_paused && g_resumeCountdown > 0 && allowed)
	{
		if (--g_resumeCountdown <= 0)
		{
			g_resumeCountdown = 0;
			g_paused = false;
			g_overrideModeActive = false;

			if (g_stopTimeHeld)
			{
				StopTime::RequestOneShot(0);
				g_stopTimeHeld = false;
			}
		}
	}

	if (!g_paused)
		return Simulate(flags);

	if (GameState::IsGamePaused())
		return Simulate(flags);

	const FrameStepper::FreezeMode effective = FrameStepper::GetEffectiveMode();

	if (effective == FrameStepper::FreezeMode::StopTime && !FrameMeter::IsSuperFlashRunning())
	{
		const bool advancing = TakeStep();

		if (advancing)
		{
			ReleaseStopTime();
			g_ticksSinceApply = kDefaultRefreshTicks;
			InterlockedExchange(&g_stepped, 1);
			return Simulate(flags);
		}

		if (g_ticksSinceApply >= kDefaultRefreshTicks)
		{
			if (StopTime::ApplyAll(kDefaultStopTimeFrames))
			{
				g_ticksSinceApply = 0;
				g_stopTimeHeld = true;
			}
		}
		else
		{
			++g_ticksSinceApply;
		}

		InterlockedIncrement64(&g_suppressed);
		return oBattleUpdate(flags);
	}

	if (!TakeStep())
	{
		if (g_repaintRequested && StopTime::IsAvailable() && !FrameMeter::IsSuperFlashRunning() &&
			StopTime::ApplyAll(kDefaultStopTimeFrames))
		{
			g_repaintRequested = false;
			g_stopTimeHeld = true;
			g_ticksSinceApply = 0;
			InterlockedExchange(&g_stepped, 1);
			InterlockedIncrement64(&g_suppressed);
			return oBattleUpdate(flags);
		}

		g_repaintRequested = false;
		return FreezeTick(flags);
	}

	ReleaseStopTime();
	InterlockedExchange(&g_stepped, 1);
	return Simulate(flags);
}

void ParseStops(const std::string& text, int* out)
{
	for (int i = 0; i < FrameMeter::kComboStops; ++i)
		out[i] = 0;

	int count = 0;
	const char* p = text.c_str();

	while (*p != '\0' && count < FrameMeter::kComboStops)
	{
		while (*p == ' ' || *p == ',')
			++p;

		if (*p == '\0')
			break;

		int value = 0;
		bool any = false;

		while (*p >= '0' && *p <= '9')
		{
			value = value * 10 + (*p - '0');
			++p;
			any = true;
		}

		if (any && value >= FrameMeter::kMinComboHits && value <= FrameMeter::kMaxComboHits)
			out[count++] = value;

		while (*p != '\0' && *p != ',')
			++p;
	}
}

void LoadAutoPauseSettings()
{
	FrameMeter::AutoPauseConfig config = FrameMeter::UnpackAutoPause(g_settings.autoPausePacked);
	ParseStops(g_settings.autoPauseComboStops, config.comboStop);
	ParseStops(g_settings.autoPauseBlockStops, config.blockStop);

	int delay = g_settings.resumeDelayFrames;
	if (delay < FrameMeter::kMinResumeFrames)
		delay = FrameMeter::kMinResumeFrames;
	if (delay > FrameMeter::kMaxResumeFrames)
		delay = FrameMeter::kMaxResumeFrames;
	config.resumeDelayFrames = delay;

	FrameMeter::SetAutoPause(config);
	g_manualResumeDelay = config.resumeDelay && config.delayOnManualPause ? config.resumeDelayFrames : 0;
}

}

bool FrameStepper::Initialize()
{
	const uint8_t* const target = BattleMap::Addresses().battleUpdate;

	if (!target)
	{
		strncpy_s(g_status, "does not work in this game version", _TRUNCATE);
		LOG("FrameStepper: %s", g_status);
		return false;
	}

	g_hooked = HookManager::CreateHook(const_cast<uint8_t*>(target), reinterpret_cast<void*>(&HookedBattleUpdate),
		reinterpret_cast<void**>(&oBattleUpdate), "BattleUpdate");

	if (g_hooked)
	{
		StopTime::Initialize();
		LoadAutoPauseSettings();

		const FreezeMode requested = g_settings.freezeMode == 1 ? FreezeMode::StopTime : FreezeMode::TickSuppress;
		if (IsModeSupported(requested))
			g_mode = requested;
	}

	strncpy_s(g_status, g_hooked ? "ready" : "could not start", _TRUNCATE);
	LOG("FrameStepper: %s (stop time %s, mode %s)", g_status,
		StopTime::IsAvailable() ? "available" : "unavailable", GetModeName(g_mode));
	return g_hooked;
}

void FrameStepper::AddTickListener(ITickListener* listener)
{
	if (listener == nullptr)
		return;

	g_tickListeners.push_back(listener);
}

bool FrameStepper::IsImplemented()
{
	return g_hooked;
}

const char* FrameStepper::StatusText()
{
	return g_status;
}

bool FrameStepper::IsPaused()
{
	return g_paused;
}

bool FrameStepper::IsFrozen()
{
	return g_hooked && g_paused && GameState::AllowsTrainingTools() && !GameState::IsGamePaused();
}

void FrameStepper::SetPaused(bool paused)
{
	if (paused && !GameState::AllowsTrainingTools())
		return;

	if (g_paused == paused)
	{
		if (paused && g_resumeCountdown > 0)
			g_resumeCountdown = 0;

		return;
	}

	if (!paused)
	{
		if (g_resumeCountdown > 0)
		{
			g_resumeCountdown = 0;
			g_paused = false;
			g_overrideModeActive = false;
			if (g_stopTimeHeld)
			{
				StopTime::RequestOneShot(0);
				g_stopTimeHeld = false;
			}
			return;
		}

		if (g_pendingResumeDelay > 0)
		{
			g_resumeCountdown = g_pendingResumeDelay;
			g_pendingResumeDelay = 0;
			return;
		}

		g_paused = false;
		g_overrideModeActive = false;
		InterlockedExchange(&g_pendingSteps, 0);

		if (g_stopTimeHeld)
		{
			StopTime::RequestOneShot(0);
			g_stopTimeHeld = false;
		}
		return;
	}

	g_paused = true;
	g_overrideModeActive = false;
	g_resumeCountdown = 0;
	g_pendingResumeDelay = g_manualResumeDelay;
	g_ticksSinceApply = kDefaultRefreshTicks;
	InterlockedExchange(&g_pendingSteps, 0);
}

void FrameStepper::TogglePaused()
{
	SetPaused(!g_paused);
}

void FrameStepper::RequestStep(int frames)
{
	if (!g_paused || frames <= 0)
		return;

	InterlockedExchangeAdd(&g_pendingSteps, frames);
}

void FrameStepper::RequestRepaint()
{
	g_repaintRequested = true;
}

FrameStepper::FreezeMode FrameStepper::GetMode()
{
	return g_mode;
}

void FrameStepper::SetMode(FreezeMode mode)
{
	if (!IsModeSupported(mode))
		return;

	if (g_mode == mode)
		return;

	g_mode = mode;

	if (g_stopTimeHeld && mode != FreezeMode::StopTime)
	{
		StopTime::RequestOneShot(0);
		g_stopTimeHeld = false;
	}
}

FrameStepper::FreezeMode FrameStepper::GetEffectiveMode()
{
	if (IsModeForced())
		return FreezeMode::TickSuppress;

	if (g_overrideModeActive && IsModeSupported(g_overrideMode))
		return g_overrideMode;

	return IsModeSupported(g_mode) ? g_mode : FreezeMode::TickSuppress;
}

bool FrameStepper::IsModeForced()
{
	return GameState::IsReplay();
}

bool FrameStepper::IsModeSupported(FreezeMode mode)
{
	if (mode == FreezeMode::TickSuppress)
		return g_hooked;

	return g_hooked && StopTime::IsAvailable();
}

const char* FrameStepper::GetModeName(FreezeMode mode)
{
	return mode == FreezeMode::StopTime ? "Hitstun Stop" : "Tick stop";
}

int FrameStepper::GetStepSize()
{
	return g_stepSize;
}

void FrameStepper::SetStepSize(int frames)
{
	g_stepSize = frames < 1 ? 1 : (frames > 60 ? 60 : frames);
}

int FrameStepper::GetResumeCountdown()
{
	return g_resumeCountdown;
}

void FrameStepper::SetManualResumeDelay(int frames)
{
	g_manualResumeDelay = frames > 0 ? frames : 0;
}

void FrameStepper::SetPausedAutomatically(int resumeDelayFrames)
{
	if (!GameState::AllowsTrainingTools())
		return;

	g_paused = true;
	g_overrideModeActive = false;
	g_resumeCountdown = 0;
	g_pendingResumeDelay = resumeDelayFrames > 0 ? resumeDelayFrames : 0;
	g_ticksSinceApply = kDefaultRefreshTicks;
	InterlockedExchange(&g_pendingSteps, 0);
}

void FrameStepper::FreezeFor(int frames, FreezeMode mode)
{
	if (frames <= 0 || !GameState::AllowsTrainingTools())
		return;

	g_paused = true;
	g_overrideModeActive = true;
	g_overrideMode = IsModeSupported(mode) ? mode : FreezeMode::TickSuppress;
	g_resumeCountdown = frames;
	g_pendingResumeDelay = 0;
	g_ticksSinceApply = kDefaultRefreshTicks;
	InterlockedExchange(&g_pendingSteps, 0);
}

bool FrameStepper::ConsumeSteppedFlag()
{
	return InterlockedExchange(&g_stepped, 0) != 0;
}

bool FrameStepper::NeedsFrozenFrameReplay()
{
	return g_settings.replayFrozenFrame && IsFrozen() && GetEffectiveMode() == FreezeMode::TickSuppress;
}

uint64_t FrameStepper::CallCount()
{
	return static_cast<uint64_t>(InterlockedCompareExchange64(&g_calls, 0, 0));
}

uint64_t FrameStepper::SuppressedCount()
{
	return static_cast<uint64_t>(InterlockedCompareExchange64(&g_suppressed, 0, 0));
}
