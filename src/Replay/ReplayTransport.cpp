#include "Replay/ReplayTransport.h"

#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Replay/ReplayControlMap.h"
#include "Replay/ReplayControls.h"
#include "Replay/ReplayGuideText.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"
#include "Replay/ReplayPad.h"
#include "Replay/ReplayPlayback.h"
#include "Replay/ReplayStreams.h"
#include "Replay/ReplayTimelineWatch.h"
#include "Training/BattleMap.h"
#include "Training/FrameStepper.h"

#include <cstdint>
#include <cstdio>

namespace {

namespace Controls = GameOffsets::ReplayControls;
namespace Replay = GameOffsets::Replay;

using BattleStep_t = int(__fastcall*)(uint8_t*);
using GuideText_t = const char*(__fastcall*)(uint32_t);

constexpr int kSkipFrames = 300;
constexpr int kFastExtraFrames = 3;
constexpr size_t kGuideBytes = 512;

ReplayControls g_controls;
bool g_available = false;
bool g_fast = false;
bool g_skip = false;

bool RoundIsOver()
{
	const ReplayControlAddresses& at = ReplayControlMap::Addresses();
	return GameValue<int>(at.roundOver) != 0 || GameValue<int>(at.timeOver) != 0;
}

bool MatchIsLeaving()
{
	return GameValue<int>(ReplayControlMap::Addresses().roundOver) == Controls::kRoundOverLeaving;
}

bool CreatesRound()
{
	return GameValue<int>(ReplayMap::Addresses().createRound) != 0;
}

bool TakesCommands()
{
	return ReplayPlayback::IsPlaying() && !ReplayPlayback::IsInIntro() && !ReplayPlayback::IsPaused() &&
		!ReplayPlayback::IsFrozen();
}

bool CanSkip()
{
	return TakesCommands() && !CreatesRound() && !FrameStepper::IsFrozen();
}

bool RunsFast()
{
	return g_fast && CanSkip() && !ReplayPlayback::IsHolding() && !ReplayPlayback::IsSlow();
}

void Apply(ReplayCommand command)
{
	switch (command)
	{
	case ReplayCommand::Hold:
		ReplayPlayback::Hold();
		break;
	case ReplayCommand::Rewind:
		ReplayPlayback::Rewind();
		break;
	case ReplayCommand::StepFrame:
		ReplayPlayback::StepFrame();
		break;
	case ReplayCommand::Skip:
		g_skip = !RoundIsOver();
		break;
	case ReplayCommand::ToggleSlow:
		ReplayPlayback::SetSlow(!ReplayPlayback::IsSlow());
		g_fast = false;
		break;
	case ReplayCommand::ToggleFast:
		g_fast = !g_fast;
		ReplayPlayback::SetSlow(false);
		LOG("ReplayTransport: fast forward %s", g_fast ? "on" : "off");
		break;
	case ReplayCommand::None:
		break;
	}
}

bool MovesReplay(ReplayCommand command)
{
	return command != ReplayCommand::None && command != ReplayCommand::ToggleSlow && command != ReplayCommand::ToggleFast;
}

int Advance(int frames, bool stopAtRoundOver, void* seek, ReplayTransport::SeekStep_t step)
{
	const auto prepare = reinterpret_cast<BattleStep_t>(ReplayControlMap::Addresses().prepareBattle);
	const auto update = reinterpret_cast<BattleStep_t>(BattleMap::Addresses().battleUpdate);
	const ReplayPad::SilencedScope silenced;

	for (int frame = 0; frame < frames; ++frame)
	{
		if (!CanSkip() || MatchIsLeaving() || (stopAtRoundOver && RoundIsOver()))
			return frame;

		uint8_t simulateOnly[] = { 1, 0, 0 };
		step(seek, nullptr);
		prepare(simulateOnly);
		update(simulateOnly);
	}

	return frames;
}

void Skip(void* seek, ReplayTransport::SeekStep_t step)
{
	const int round = ReplayStreams::CurrentRound();
	const int from = ReplayStreams::FramesPlayed(round);

	ReplayPlayback::Release();
	const int frames = Advance(kSkipFrames, true, seek, step);

	if (!CreatesRound())
		ReplayPlayback::Hold();

	LOG("ReplayTransport: skipped %d frame(s) of round %d, from %d to %d%s", frames, round + 1, from,
		ReplayStreams::FramesPlayed(round), RoundIsOver() ? ", the round is over" : "");
}

const char* Label(uint32_t index)
{
	const char* const text = reinterpret_cast<GuideText_t>(ReplayControlMap::Addresses().guideText)(index);
	return text != nullptr ? text : "";
}

// The game's text routine takes x and y in registers and leaves the stack to its caller.
void DrawGuideLine(const char* text, int y)
{
	uint8_t* const draw = ReplayControlMap::Addresses().drawGuide;

	__asm
	{
		push 0
		push 0
		push 0
		push 0
		push 0x3E7
		push -1
		push text
		push 1
		mov ecx, 0x500
		mov edx, y
		call draw
		add esp, 0x20
	}
}

void DrawGuide()
{
	char text[kGuideBytes] = {};
	snprintf(text, sizeof(text), "%%SQUARE%%%s %%TRIANGLE%%%s", Label(Controls::kLabelInputs), Label(Controls::kLabelGuide));
	DrawGuideLine(text, Controls::kGuideFirstY);

	ReplayGuideLabels labels = {};
	labels.confirm = Label(ReplayPlayback::IsHolding() ? Controls::kLabelResume : Controls::kLabelPause);
	labels.stepFrame = Label(Controls::kLabelStepFrame);
	labels.rewind = Label(Controls::kLabelRewind);
	labels.skip = "Forward";
	labels.slow = Label(ReplayPlayback::IsSlow() ? Controls::kLabelSlowOff : Controls::kLabelSlowOn);
	labels.fast = g_fast ? "Stop Fast Forwarding" : "Fast Forward";
	labels.previousRound = Label(Controls::kLabelPreviousRound);
	labels.nextRound = ReplayStreams::CurrentRound() + 1 < ReplayStreams::Rounds() ? Label(Controls::kLabelNextRound) : nullptr;

	ReplayGuideText::Compose(labels, text, sizeof(text));
	DrawGuideLine(text, Controls::kGuideSecondY);
}

}

void ReplayTransport::Install()
{
	g_available = ReplayControlMap::Initialize();
	LOG("ReplayTransport: %s", g_available ? "ready" : "not available, the game's own replay buttons stay");
}

bool ReplayTransport::IsAvailable()
{
	return g_available;
}

bool ReplayTransport::IsFast()
{
	return g_fast;
}

void ReplayTransport::RunKeys(Keys_t original)
{
	const ReplayPlayback::Controls before = ReplayPlayback::ReadControls();
	original();

	if (!ReplayPlayback::IsPlaying())
		Stop();

	ReplayCommand command = ReplayCommand::None;

	if (g_available && TakesCommands())
	{
		const ReplayButtons buttons = ReplayPad::Read();
		command = g_controls.Choose(buttons, before.hold != 0);

		if (!buttons.BelongToGame())
			ReplayPlayback::WriteControls(before);

		Apply(command);
	}

	const bool paused = before.hold == 0 && ReplayPlayback::IsHolding();
	ReplayTimelineWatch::OnReplayKeys(paused || MovesReplay(command) || (g_fast && !ReplayPlayback::IsHolding()));
}

void ReplayTransport::RunGuide(Keys_t original)
{
	const bool replaced = g_available && TakesCommands() && GameValue<int>(ReplayControlMap::Addresses().guideShown) != 0;

	{
		const ReplayPlayback::HiddenScope hidden(replaced);
		original();
	}

	if (replaced)
		DrawGuide();
}

void ReplayTransport::RunSeekStep(void* seek, SeekStep_t original)
{
	const bool skipping = g_skip && CanSkip();
	g_skip = false;

	if (skipping)
		Skip(seek, original);
	else if (RunsFast())
		Advance(kFastExtraFrames, false, seek, original);

	if (g_fast && MatchIsLeaving())
		g_fast = false;

	if (!CreatesRound())
		original(seek, nullptr);

	if (skipping)
		ReplayPlayback::MarkMoved();
}

void ReplayTransport::Stop()
{
	g_fast = false;
	g_skip = false;
}
