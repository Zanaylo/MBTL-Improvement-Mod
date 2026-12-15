#include "Replay/ReplayPlayback.h"

#include "Game/GameOffsets.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"
#include "Training/BattleMap.h"

#include <cstdint>

namespace {

namespace Replay = GameOffsets::Replay;

template <typename T>
T& Seek(uintptr_t offset)
{
	return GameValue<T>(ReplayMap::Addresses().seek + offset);
}

}

bool ReplayPlayback::IsPlaying()
{
	return ReplayMap::IsComplete() && GameValue<int>(ReplayMap::Addresses().mode) == Replay::kModePlayback;
}

bool ReplayPlayback::IsInIntro()
{
	return GameValue<int>(ReplayMap::Addresses().introState) == Replay::kIntroRunning;
}

bool ReplayPlayback::IsPaused()
{
	const uintptr_t pause = BattleMap::Addresses().pause;
	return pause != 0 && GameValue<int>(pause) != 0;
}

int ReplayPlayback::SeekFrame()
{
	return GameValue<int>(ReplayMap::Addresses().seek + Replay::kSeekFrame);
}

bool ReplayPlayback::IsFrozen()
{
	return GameValue<int>(ReplayMap::Addresses().freeze) != 0;
}

bool ReplayPlayback::IsHolding()
{
	return Seek<int>(Replay::kSeekHold) != 0;
}

bool ReplayPlayback::IsSlow()
{
	return Seek<uint8_t>(Replay::kSeekSlow) != 0;
}

ReplayPlayback::Controls ReplayPlayback::ReadControls()
{
	return { Seek<int>(Replay::kSeekHold), Seek<int>(Replay::kSeekStep), Seek<uint8_t>(Replay::kSeekHoldToggle),
		Seek<uint8_t>(Replay::kSeekRewind), Seek<uint8_t>(Replay::kSeekSlow) };
}

void ReplayPlayback::WriteControls(const Controls& controls)
{
	Seek<int>(Replay::kSeekHold) = controls.hold;
	Seek<int>(Replay::kSeekStep) = controls.step;
	Seek<uint8_t>(Replay::kSeekHoldToggle) = controls.stepFrame;
	Seek<uint8_t>(Replay::kSeekRewind) = controls.rewind;
	Seek<uint8_t>(Replay::kSeekSlow) = controls.slow;
}

void ReplayPlayback::Hold()
{
	Seek<int>(Replay::kSeekHold) = Replay::kHoldHere;
}

void ReplayPlayback::Release()
{
	Seek<int>(Replay::kSeekHold) = 0;
	Seek<uint8_t>(Replay::kSeekHoldToggle) = 0;
}

void ReplayPlayback::Rewind()
{
	Seek<uint8_t>(Replay::kSeekRewind) = 1;
	Seek<int>(Replay::kSeekStep) = -1;
}

void ReplayPlayback::StepFrame()
{
	Hold();
	Seek<uint8_t>(Replay::kSeekHoldToggle) = 1;
}

void ReplayPlayback::SetSlow(bool slow)
{
	Seek<uint8_t>(Replay::kSeekSlow) = slow ? 1 : 0;
}

void ReplayPlayback::MarkMoved()
{
	Seek<uint8_t>(Replay::kSeekMoved) = 1;
}

void ReplayPlayback::StopSeeking()
{
	const uintptr_t seek = ReplayMap::Addresses().seek;

	GameValue<int>(seek + Replay::kSeekHold) = 0;
	GameValue<int>(seek + Replay::kSeekStep) = 0;
	GameValue<uint8_t>(seek + Replay::kSeekHoldToggle) = 0;
	GameValue<uint8_t>(seek + Replay::kSeekMoved) = 0;
	GameValue<uint8_t>(seek + Replay::kSeekSlow) = 0;
}

void ReplayPlayback::FreezeThisFrame()
{
	GameValue<int>(ReplayMap::Addresses().freeze) = 1;
}

void ReplayPlayback::CancelRoundCreation()
{
	GameValue<int>(ReplayMap::Addresses().createRound) = 0;
}

ReplayPlayback::HiddenScope::HiddenScope(bool hide)
	: m_hidden(hide)
{
	if (!m_hidden)
		return;

	int& mode = GameValue<int>(ReplayMap::Addresses().mode);
	m_mode = mode;
	mode = Replay::kModeNone;
}

ReplayPlayback::HiddenScope::~HiddenScope()
{
	if (m_hidden)
		GameValue<int>(ReplayMap::Addresses().mode) = m_mode;
}
