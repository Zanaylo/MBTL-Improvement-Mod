#include "Network/VersusCatchUp.h"

#include "Core/interfaces.h"
#include "Core/utils.h"
#include "Game/FrameWaitSkip.h"
#include "Game/GameOffsets.h"
#include "Network/FrameGapCatchUp.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/NetcodeMap.h"
#include "Network/RollbackStats.h"

#include <algorithm>
#include <cstdint>

namespace {

constexpr int kAdvantageWindowFrames = 40;
constexpr int kStartGapFrames = 2;
constexpr int kSettleFrames = 120;

// The game's own correction holds twice the lead and repeats half of it: 0.5 holds a second in player logs, with the
// lead changing sides. Simulated, one frame early on one side alone brings that to about 4 a minute.
constexpr int kStartLeadFrames = 1;
constexpr int kMostHoldsAtOnce = 3;
constexpr int kFramesBetweenHolds = 15;

FrameGapCatchUp g_gap(kAdvantageWindowFrames, kStartGapFrames, kSettleFrames);
FrameGapCatchUp g_lead(kAdvantageWindowFrames, kStartLeadFrames, kSettleFrames);
uint32_t g_session = 0;
int g_lastFrame = -1;
bool g_hurrying = false;

bool IsHoldingFrames()
{
	const uintptr_t address = NetcodeMap::Addresses().pendingHolds;
	int holds = 0;

	return address == 0 || !TryRead(address, holds) || holds != 0;
}

bool IsPlayingAVersusMatch(const NetLink::Snapshot& link)
{
	return g_settings.versusCatchUp && link.backend == NetLink::Backend_Players && link.ggpoRead && link.hasPeer &&
		link.peer.state == GameOffsets::Ggpo::kStateRunning && !link.synchronizing && RollbackStats::IsNetplayActive() &&
		NetcodeMap::Addresses().pendingHolds != 0;
}

void StandDown()
{
	g_gap.Reset();
	g_lead.Reset();
	g_lastFrame = -1;
}

void Follow(uint32_t session)
{
	if (session == g_session)
		return;

	StandDown();
	g_session = session;
}

bool SimulationAdvanced(int frame)
{
	const bool advanced = g_lastFrame >= 0 && frame > g_lastFrame;
	g_lastFrame = frame;
	return advanced;
}

void HoldFrames(int frames, int netplayFrame)
{
	const NetcodeAddresses& at = NetcodeMap::Addresses();

	if (!TryWrite(at.holdSpacing, kFramesBetweenHolds) || !TryWrite(at.pendingHolds, frames))
		return;

	NetLog::Write("versus pace: %d frame(s) ahead of the opponent at netplay frame %d, holding %d",
		g_lead.LastGapFrames(), netplayFrame, frames);
}

void HoldWhenAhead(const NetLink::Endpoint& peer, int frame)
{
	const bool wasRunning = g_lead.IsHurrying();

	if (g_lead.Update(peer.remoteBehind, peer.localBehind) && !wasRunning)
		HoldFrames((std::min)(g_lead.LastGapFrames(), kMostHoldsAtOnce), frame);
}

void HurryWhenBehind(const NetLink::Endpoint& peer, int frame)
{
	const bool wasRunning = g_gap.IsHurrying();

	if (!FrameWaitSkip::IsMeasured() || !g_gap.Update(peer.localBehind, peer.remoteBehind))
		return;

	g_hurrying = true;

	if (!wasRunning)
	{
		NetLog::Write("versus catch-up: %d frame(s) behind the opponent at netplay frame %d, running them without the "
			"frame wait", g_gap.LastGapFrames(), frame);
	}

	FrameWaitSkip::SkipNextWait();
}

}

void VersusCatchUp::Update()
{
	g_hurrying = false;
	const NetLink::Snapshot& link = NetLink::Current();

	if (!IsPlayingAVersusMatch(link))
	{
		StandDown();
		return;
	}

	Follow(link.session);

	const int frame = RollbackStats::GetFrame();

	if (!SimulationAdvanced(frame))
		return;

	if (IsHoldingFrames())
		return;

	HoldWhenAhead(link.peer, frame);
	HurryWhenBehind(link.peer, frame);
}

bool VersusCatchUp::IsHurrying()
{
	return g_hurrying;
}
