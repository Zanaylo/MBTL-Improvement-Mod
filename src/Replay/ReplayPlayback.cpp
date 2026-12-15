#include "Replay/ReplayPlayback.h"

#include "Game/GameOffsets.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"
#include "Training/BattleMap.h"

#include <cstdint>

namespace {

namespace Replay = GameOffsets::Replay;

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

void ReplayPlayback::StopSeeking()
{
	const uintptr_t seek = ReplayMap::Addresses().seek;

	GameValue<int>(seek + Replay::kSeekHold) = 0;
	GameValue<int>(seek + Replay::kSeekStep) = 0;
	GameValue<uint8_t>(seek + Replay::kSeekHoldToggle) = 0;
	GameValue<uint8_t>(seek + Replay::kSeekMoved) = 0;
	GameValue<uint8_t>(seek + Replay::kSeekFastForward) = 0;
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
