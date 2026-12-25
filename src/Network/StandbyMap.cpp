#include "Network/StandbyMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

#include <iterator>

namespace {

namespace Code = GameOffsets::Standby;

uintptr_t GlobalAt(const uint8_t* code, size_t at)
{
	const uintptr_t global = code != nullptr ? ImageScanner::ReadDword(code + at) : 0;
	return ImageScanner::InData(global) ? global : 0;
}

bool Check(const char* name, uintptr_t address)
{
	Anchors::Record(name, address, "ranked standby");

	if (address != 0)
		return true;

	LOG("StandbyMap: %s was not found in this game version", name);
	return false;
}

bool Check(const char* name, const uint8_t* address)
{
	return Check(name, reinterpret_cast<uintptr_t>(address));
}

}

bool StandbyMap::Find(StandbyAddresses& out)
{
	if (!ImageScanner::Initialize())
		return false;

	const uint8_t* const offline = BytePattern::FindOnly(ImageScanner::Code(), Code::kOfflineCheck);

	out.abort = BytePattern::FindOnly(ImageScanner::Code(), Code::kAbort);
	out.restart = BytePattern::FindOnly(ImageScanner::Code(), Code::kRestart);
	out.pollStop = BytePattern::FindOnly(ImageScanner::Code(), Code::kPollStop);
	out.exitReason = GlobalAt(out.abort, Code::kAbortExitReasonAt);
	out.state = GlobalAt(out.restart, Code::kRestartStateAt);
	out.waiting = GlobalAt(out.pollStop, Code::kPollFlagAt);
	out.matchmaker = GlobalAt(out.pollStop, Code::kPollMatchmakerAt);

	bool found = Check("Standby abort", out.abort);
	found &= Check("Standby restart", out.restart);
	found &= Check("Standby stop poll", out.pollStop);
	found &= Check("Standby exit reason", out.exitReason);
	found &= Check("Standby state", out.state);
	found &= Check("Standby flag", out.waiting);
	found &= Check("Matchmaker", out.matchmaker);

	for (size_t i = 0; i < std::size(out.offlineFlags); ++i)
	{
		out.offlineFlags[i] = GlobalAt(offline, Code::kOfflineFlagsAt[i]);
		found &= Check("Network offline flag", out.offlineFlags[i]);
	}

	return found;
}
