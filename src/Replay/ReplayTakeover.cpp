#include "Replay/ReplayTakeover.h"

#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Game/SceneMap.h"
#include "Hooks/HookManager.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"
#include "Replay/ReplayPlayback.h"
#include "Replay/ReplaySnapshot.h"
#include "Replay/ReplayTimelineWatch.h"
#include "Replay/ReplayTransport.h"
#include "Replay/TakeoverPads.h"
#include "Training/Dummy/TrainingInputMap.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"
#include "Training/Players.h"

namespace {

namespace Chara = GameOffsets::Meter::Chara;
namespace Replay = GameOffsets::Replay;

using SeekStep_t = void(__fastcall*)(void*, void*);
using FeedInput_t = void(__fastcall*)(uint8_t*, uint32_t);
using Step_t = void(__cdecl*)();
using ConsumeRequest_t = void(__fastcall*)(int*, void*);

SeekStep_t oSeekStep = nullptr;
FeedInput_t oFeedInput = nullptr;
Step_t oInputStep = nullptr;
Step_t oReplayKeys = nullptr;
Step_t oKeyGuide = nullptr;
ConsumeRequest_t oConsumeRequest = nullptr;
void* oMatchDecider = nullptr;

TakeoverSession g_session;
ReplaySnapshot g_snapshot;
ReplayTakeover::Stats g_stats;
TakeoverAction g_pending = TakeoverAction::None;
int g_pendingSide = 0;
uint32_t g_scene = 0;
bool g_available = false;
bool g_loggedFirstInput = false;
bool g_resetKeyWasDown = false;
volatile uint8_t g_roundsHeld = 0;
const char* g_status = "not set up yet";

uint32_t CurrentScene()
{
	const uintptr_t scene = SceneMap::Addresses().sceneId;
	return scene != 0 ? GameValue<uint32_t>(scene) : 0;
}

void FollowSession()
{
	g_roundsHeld = g_session.IsRunning() ? 1 : 0;
}

void End(const char* reason)
{
	LOG("ReplayTakeover: ended, %s (%u player frame(s), %u round over(s))", reason, g_stats.playerFrames,
		g_stats.roundOvers);
	g_pending = TakeoverAction::None;
	g_resetKeyWasDown = false;
	g_session.Abort();
	FollowSession();
}

bool PollTrainingReset(bool paused)
{
	const bool keyDown = TakeoverPads::ResetKeyDown(g_stats.pad);
	const bool keyEdge = keyDown && !g_resetKeyWasDown;
	g_resetKeyWasDown = keyDown;

	if (paused)
		return false;

	return keyEdge || TakeoverPads::ResetButtonPressed(g_stats.pad);
}

bool LoadSnapshot()
{
	if (!g_snapshot.Load())
	{
		End("the snapshot could not be loaded");
		return false;
	}

	++g_stats.loads;
	return true;
}

void Start(void* seek)
{
	const int before = ReplayPlayback::SeekFrame();
	oSeekStep(seek, nullptr);

	const bool held = GameValue<int>(ReplayMap::Addresses().seek + Replay::kSeekHold) != 0;
	g_snapshot.Take(held ? ReplayPlayback::SeekFrame() : before);
	ReplayPlayback::StopSeeking();

	if (!g_session.Apply(TakeoverAction::Start, g_pendingSide))
		return;

	const int pad = g_stats.pad;
	const uint32_t seekSteps = g_stats.seekSteps;
	g_stats = {};
	g_stats.pad = pad;
	g_stats.seekSteps = seekSteps;
	g_stats.snapshotFrame = g_snapshot.Frame();
	g_scene = CurrentScene();
	g_resetKeyWasDown = TakeoverPads::ResetKeyDown(pad);
	FollowSession();

	LOG("ReplayTakeover: %dP taken at replay frame %d, %d stream(s), pad %d (slots were %d / %d), scene %u",
		g_pendingSide + 1, g_snapshot.Frame(), g_snapshot.Streams(), pad, TakeoverPads::Slot(0), TakeoverPads::Slot(1),
		g_scene);
}

void RunPending(void* seek)
{
	const TakeoverAction action = g_pending;
	g_pending = TakeoverAction::None;

	if (action == TakeoverAction::Start)
	{
		Start(seek);
		return;
	}

	if (!g_session.Apply(action))
		return;

	LOG("ReplayTakeover: action %d, %dP%s, take %s", static_cast<int>(action), g_session.ControlledSide() + 1,
		g_session.IsPlus() ? " (Plus)" : "", g_session.HasTake() ? "kept" : "empty");
	FollowSession();

	if (LoadSnapshot() && !g_session.IsRunning())
		oSeekStep(seek, nullptr);
}

// A replay of a match against the CPU has no inputs for the CPU side: the AI plays it again on its own path and
// FeedInput is never called for it. The flag is part of the battle state, so loading the snapshot gives it back.
void TakeSidesFromAi()
{
	for (int side = 0; side < Players::kTeams; ++side)
	{
		if (g_session.SourceOf(side) != InputSource::Replay && Players::TakeFromAi(side))
			LOG("ReplayTakeover: %dP was the CPU, now it takes inputs", side + 1);
	}
}

void TickStandby()
{
	if (FrameStepper::IsFrozen() || !g_session.TickLeadIn() || !LoadSnapshot())
		return;

	g_loggedFirstInput = false;
	TakeSidesFromAi();
	LOG("ReplayTakeover: %dP handed to pad %d", g_session.ControlledSide() + 1, g_stats.pad);
}

void __fastcall HookedSeekStep(void* seek, void*)
{
	++g_stats.seekSteps;

	if (g_session.IsRunning() && !ReplayPlayback::IsPlaying())
		End("the replay stopped playing");

	const bool waiting = g_pending != TakeoverAction::None;

	if ((!waiting && !g_session.IsRunning()) || !ReplayPlayback::IsPlaying())
	{
		g_pending = TakeoverAction::None;
		g_resetKeyWasDown = false;
		ReplayTransport::RunSeekStep(seek, oSeekStep);
		return;
	}

	const bool paused = ReplayPlayback::IsPaused();
	const bool resetPressed = PollTrainingReset(paused);

	if (paused)
		return;

	if (!waiting && g_session.IsRunning() && resetPressed)
		g_pending = TakeoverAction::Restart;

	if (g_pending != TakeoverAction::None)
		RunPending(seek);
	else if (g_session.IsStandby())
		TickStandby();
}

void __cdecl HookedInputStep()
{
	++g_stats.inputSteps;

	if (!g_session.IsActive())
	{
		oInputStep();
		return;
	}

	const TakeoverPads::Route route(g_session.ControlledSide(), g_stats.pad);
	oInputStep();
}

void RecordPlayer(uint32_t slot, uint32_t word)
{
	g_session.Record(static_cast<int>(slot), word);
	++g_stats.playerFrames;

	if (g_loggedFirstInput || word == 0)
		return;

	g_loggedFirstInput = true;
	LOG("ReplayTakeover: first pad input %08X on slot %u after %u frame(s)", word, slot, g_stats.playerFrames);
}

void __fastcall HookedFeedInput(uint8_t* chara, uint32_t slot)
{
	++g_stats.feeds;

	const InputSource source = g_session.SourceOf(chara[Chara::kSide]);

	if (source == InputSource::Replay || !ReplayPlayback::IsPlaying() || ReplayPlayback::IsInIntro())
	{
		oFeedInput(chara, slot);
		return;
	}

	uint32_t& word = *reinterpret_cast<uint32_t*>(chara + TrainingInputMap::Addresses().charaInputOffset);

	if (source == InputSource::Player)
	{
		RecordPlayer(slot, word);
		return;
	}

	word = g_session.NextTakeWord(static_cast<int>(slot));
	++g_stats.takeFrames;
}

void __cdecl HookedReplayKeys()
{
	if (!g_session.IsRunning())
	{
		ReplayTransport::RunKeys(oReplayKeys);
		return;
	}

	const ReplayPlayback::HiddenScope hidden(true);
	ReplayTransport::Stop();
	oReplayKeys();
	ReplayTimelineWatch::OnReplayKeys(false);
}

void __cdecl HookedKeyGuide()
{
	if (!g_session.IsRunning())
	{
		ReplayTransport::RunGuide(oKeyGuide);
		return;
	}

	const ReplayPlayback::HiddenScope hidden(true);
	oKeyGuide();
}

// The callers keep a live value in edx across this call.
__declspec(naked) void HookedMatchDecider()
{
	__asm
	{
		cmp byte ptr [g_roundsHeld], 0
		jne held
		jmp dword ptr [oMatchDecider]
	held:
		xor eax, eax
		ret
	}
}

void __fastcall HookedConsumeRequest(int* request, void*)
{
	if (!g_session.IsRunning() || *request == 0)
	{
		oConsumeRequest(request, nullptr);
		return;
	}

	if (*request != Replay::kRequestNextRound && *request != Replay::kRequestRestartRound)
	{
		LOG("ReplayTakeover: round request %d", *request);
		End("the match was left");
		oConsumeRequest(request, nullptr);
		return;
	}

	++g_stats.roundOvers;
	LOG("ReplayTakeover: round over (request %d), restarting from the snapshot", *request);
	*request = 0;
	ReplayPlayback::CancelRoundCreation();
	g_pending = TakeoverAction::Restart;
}

template <typename Function>
bool Hook(uint8_t* target, void* detour, Function& original, const char* label)
{
	return HookManager::CreateHook(target, detour, reinterpret_cast<void**>(&original), label);
}

bool CreateHooks()
{
	const ReplayAddresses& at = ReplayMap::Addresses();

	return Hook(at.seekStep, reinterpret_cast<void*>(&HookedSeekStep), oSeekStep, "ReplayTakeover::SeekStep") &&
		Hook(at.inputStep, reinterpret_cast<void*>(&HookedInputStep), oInputStep, "ReplayTakeover::InputStep") &&
		Hook(at.feedInput, reinterpret_cast<void*>(&HookedFeedInput), oFeedInput, "ReplayTakeover::FeedInput") &&
		Hook(at.replayKeys, reinterpret_cast<void*>(&HookedReplayKeys), oReplayKeys, "ReplayTakeover::ReplayKeys") &&
		Hook(at.keyGuide, reinterpret_cast<void*>(&HookedKeyGuide), oKeyGuide, "ReplayTakeover::KeyGuide") &&
		Hook(at.matchDecider, reinterpret_cast<void*>(&HookedMatchDecider), oMatchDecider,
			"ReplayTakeover::MatchDecider") &&
		Hook(at.consumeRequest, reinterpret_cast<void*>(&HookedConsumeRequest), oConsumeRequest,
			"ReplayTakeover::ConsumeRequest");
}

class Freezer final : public ITickListener
{
public:
	void BeforeBattleTick() override
	{
		if (!g_session.IsStandby() || ReplayPlayback::IsPaused())
			return;

		ReplayPlayback::FreezeThisFrame();
		++g_stats.frozenFrames;
	}

	void OnBattleTick() override {}
};

class SceneGuard final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override
	{
		if (g_session.IsRunning() && CurrentScene() != g_scene)
			End("the scene changed");
	}
};

Freezer g_freezer;
SceneGuard g_sceneGuard;

}

bool ReplayTakeover::Install()
{
	const TrainingInputAddresses& input = TrainingInputMap::Addresses();

	if (!ReplayMap::IsComplete() || input.inputPadSlots == 0 || input.charaInputOffset == 0)
	{
		g_status = "does not work in this game version";
		LOG("ReplayTakeover: %s", g_status);
		return false;
	}

	g_available = CreateHooks();
	g_status = g_available ? "ready" : "could not hook the replay";
	LOG("ReplayTakeover: %s", g_status);
	return g_available;
}

bool ReplayTakeover::IsAvailable()
{
	return g_available;
}

bool ReplayTakeover::CanOffer()
{
	return g_available && ReplayPlayback::IsPlaying() && GameState::IsOnlineKnown() && !GameState::IsOnline();
}

void ReplayTakeover::Request(TakeoverAction action, int side)
{
	if (!CanOffer() || !g_session.Allows(action))
		return;

	if (action == TakeoverAction::Start)
		g_stats.pad = TakeoverPads::Choose();

	g_pendingSide = side;
	g_pending = action;
}

const TakeoverSession& ReplayTakeover::Session()
{
	return g_session;
}

const ReplayTakeover::Stats& ReplayTakeover::GetStats()
{
	return g_stats;
}

const char* ReplayTakeover::StatusText()
{
	return g_status;
}

ITickListener* ReplayTakeover::TickListener()
{
	return &g_freezer;
}

IDeviceListener* ReplayTakeover::SceneListener()
{
	return &g_sceneGuard;
}
