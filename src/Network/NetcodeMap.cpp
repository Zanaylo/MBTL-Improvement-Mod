#include "Network/NetcodeMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"
#include "Network/NetplayMap.h"

namespace {

namespace Code = GameOffsets::NetcodeSites;

NetcodeAddresses g_addresses;

std::vector<uint8_t*> FindAll(const char* pattern, size_t at)
{
	std::vector<uint8_t*> sites = BytePattern::FindAll(ImageScanner::Code(), pattern);

	for (uint8_t*& site : sites)
		site += at;

	return sites;
}

uint8_t* Find(const char* pattern, size_t at)
{
	uint8_t* const match = BytePattern::FindOnly(ImageScanner::Code(), pattern);
	return match != nullptr ? match + at : nullptr;
}

uintptr_t GlobalAt(const uint8_t* operand)
{
	const uintptr_t global = operand != nullptr ? ImageScanner::ReadDword(operand) : 0;
	return ImageScanner::InData(global) ? global : 0;
}

uintptr_t SameGlobalAt(const std::vector<uint8_t*>& operands)
{
	const uintptr_t global = operands.empty() ? 0 : GlobalAt(operands.front());

	for (const uint8_t* operand : operands)
	{
		if (GlobalAt(operand) != global)
			return 0;
	}

	return global;
}

bool Check(const char* name, uintptr_t address)
{
	Anchors::Record(name, address, "netplay tuning");

	if (address != 0)
		return true;

	LOG("NetcodeMap: %s was not found in this game version", name);
	return false;
}

bool Check(const char* name, const uint8_t* address)
{
	return Check(name, reinterpret_cast<uintptr_t>(address));
}

bool FindPacing(PacingSites& out)
{
	out.spread = Find(Code::kPacingSpread, Code::kPacingSpreadAt);
	out.rearmSpread = Find(Code::kPacingRearm, Code::kPacingSpreadAt);
	out.nextCheck = Find(Code::kPacingNextCheck, Code::kPacingNextCheckAt);
	out.averageDivisor = Find(Code::kPacingAverages, Code::kPacingAveragesAt);
	out.tailBranch = Find(Code::kPacingTail, Code::kPacingTailBranchAt);
	out.roundTripRead = Find(Code::kPacingRoundTrip, 0);

	bool found = Check("Time sync spread", out.spread);
	found &= Check("Time sync follow-up spread", out.rearmSpread);
	found &= Check("Time sync next check", out.nextCheck);
	found &= Check("Time sync averages", out.averageDivisor);
	found &= Check("Time sync follow-up", out.tailBranch);
	found &= Check("Time sync round trip", out.roundTripRead);
	return found;
}

bool FindConnect(ConnectSites& out)
{
	out.syncRetry = Find(Code::kSyncRetry, Code::kSyncRetryAt);
	out.profileChunk = Find(Code::kProfileChunk, Code::kProfileChunkAt);
	out.matchWaits = FindAll(Code::kMatchProfileWait, Code::kWaitAt);

	for (uint8_t* site : FindAll(Code::kMatchConnectWait, Code::kWaitAt))
		out.matchWaits.push_back(site);

	out.roomWait = Find(Code::kRoomProfileWait, Code::kWaitAt);
	out.probeInterval = GlobalAt(Find(Code::kProbeInterval, Code::kProbeIntervalAt));

	bool found = Check("GGPO sync retry", out.syncRetry);
	found &= Check("Match profile chunk size", out.profileChunk);
	found &= Check("Match profile wait", out.matchWaits.empty() ? nullptr : out.matchWaits.front());
	found &= Check("Room profile wait", out.roomWait);
	found &= Check("Profile probe interval", out.probeInterval);
	return found;
}

bool FindSaveState(SaveStateSites& out)
{
	uint8_t* const save = NetplayMap::Addresses().saveState;

	out.allocation = save != nullptr ? save + Code::kSaveAllocationAt : nullptr;
	out.release = Find(Code::kFreeState, Code::kFreeStateCallAt);

	bool found = Check("GGPO state allocation", out.allocation);
	found &= Check("GGPO state release", out.release);
	return found;
}

}

bool NetcodeMap::Initialize()
{
	if (!ImageScanner::Initialize())
		return false;

	bool complete = FindPacing(g_addresses.pacing);
	complete &= FindConnect(g_addresses.connect);
	complete &= FindSaveState(g_addresses.saveState);

	g_addresses.packetSend = Find(Code::kPacketSend, 0);
	g_addresses.protocolLog = Find(Code::kProtocolLog, 0);
	g_addresses.udpLog = Find(Code::kUdpLog, 0);
	g_addresses.active = SameGlobalAt(FindAll(Code::kPacingGate, Code::kPacingGateActiveAt));
	g_addresses.pendingHolds = GlobalAt(Find(Code::kPacingSpread, Code::kPacingSpreadPendingAt));
	g_addresses.holdSpacing = GlobalAt(Find(Code::kPacingSpread, Code::kPacingSpreadSpacingAt));
	g_addresses.holdLevel = GlobalAt(Find(Code::kPacingTail, Code::kPacingTailLevelAt));
	g_addresses.inputDelay = SameGlobalAt(FindAll(Code::kDefaultDelay, Code::kDefaultDelayAt));
	g_addresses.receive.ggpoCopy = Find(Code::kGgpoReceive, Code::kGgpoReceiveCopyAt);
	g_addresses.receive.matchCopy = Find(Code::kMatchReceive, Code::kMatchReceiveCopyAt);
	g_addresses.matchStage = SameGlobalAt(FindAll(Code::kMatchProfileWait, Code::kMatchStageAt));
	g_addresses.replaySaveMenu = GlobalAt(Find(Code::kReplaySaveMenu, Code::kReplaySaveMenuAt));

	complete &= Check("GGPO packet send", g_addresses.packetSend);
	complete &= Check("GGPO protocol log", g_addresses.protocolLog);
	complete &= Check("GGPO socket log", g_addresses.udpLog);
	complete &= Check("Netplay active flag", g_addresses.active);
	complete &= Check("Time sync pending holds", g_addresses.pendingHolds);
	complete &= Check("Time sync hold spacing", g_addresses.holdSpacing);
	complete &= Check("Time sync level", g_addresses.holdLevel);
	complete &= Check("Input delay option", g_addresses.inputDelay);
	complete &= Check("GGPO receive copy", g_addresses.receive.ggpoCopy);
	complete &= Check("Match receive copy", g_addresses.receive.matchCopy);
	complete &= Check("Match connection stage", g_addresses.matchStage);
	complete &= Check("Replay save menu", g_addresses.replaySaveMenu);
	return complete;
}

const NetcodeAddresses& NetcodeMap::Addresses()
{
	return g_addresses;
}
