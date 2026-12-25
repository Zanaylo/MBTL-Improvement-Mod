#include "Network/TimeSyncPatch.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"

#include <cstring>

namespace {

namespace Code = GameOffsets::NetcodeSites;

static_assert(TimeSyncPatch::kGameInterval == Code::kPacingInterval);

const float g_halvedDivisor = Code::kPacingAverageDivisor * 2.0f;

bool IsSafeInterval(int interval)
{
	return interval >= TimeSyncPatch::kShortestInterval && interval <= TimeSyncPatch::kGameInterval;
}

void AddInterval(const PacingSites& sites, int interval, std::vector<OperandPatch>& out)
{
	if (interval == TimeSyncPatch::kGameInterval || !IsSafeInterval(interval))
		return;

	for (uint8_t* site : { sites.spread, sites.rearmSpread, sites.nextCheck })
		out.push_back(OperandPatches::Dword(site, Code::kPacingInterval, static_cast<uint32_t>(interval)));
}

void AddHalvedGap(const PacingSites& sites, std::vector<OperandPatch>& out)
{
	uint32_t gameDivisor = 0;
	float value = 0.0f;

	// The game shares this 40.0 with other code, so only the operand that loads it may change.
	if (sites.averageDivisor == nullptr || !TryReadMemory(&gameDivisor, sites.averageDivisor, sizeof(gameDivisor)) ||
		!TryRead(gameDivisor, value) || value != Code::kPacingAverageDivisor)
	{
		gameDivisor = 0;
	}

	const auto halved = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_halvedDivisor));
	out.push_back(OperandPatches::Dword(sites.averageDivisor, gameDivisor, halved));
}

}

NetcodeChoice::Values TimeSyncPatch::Resolve(const NetcodeChoice::Values& chosen, bool stayLevel)
{
	if (!stayLevel)
		return chosen;

	NetcodeChoice::Values values = chosen;
	values.timeSyncTail = false;
	values.timeSyncHalveGap = true;
	return values;
}

std::vector<OperandPatch> TimeSyncPatch::Plan(const PacingSites& sites, const NetcodeChoice::Values& wanted)
{
	std::vector<OperandPatch> patches;

	AddInterval(sites, wanted.timeSyncInterval, patches);

	if (!wanted.timeSyncTail)
		patches.push_back(OperandPatches::Byte(sites.tailBranch, Code::kJumpIfBelowOrEqual, Code::kJumpAlways));

	if (wanted.timeSyncHalveGap)
		AddHalvedGap(sites, patches);

	return patches;
}

bool TimeSyncPatch::Install()
{
	const NetcodeChoice::Values wanted = Resolve(NetcodeChoice::FromSettings(), g_settings.versusCatchUp);
	const std::vector<OperandPatch> patches = Plan(NetcodeMap::Addresses().pacing, wanted);

	if (patches.empty())
	{
		LOG("TimeSyncPatch: the game's pacing is left alone");
		return true;
	}

	const bool applied = OperandPatches::Apply(patches);

	LOG("TimeSyncPatch: %s, a check every %d frames, follow-up holds %s, holding for %s",
		applied ? "in place" : "NOT applied, the game's pacing is left alone", wanted.timeSyncInterval,
		wanted.timeSyncTail ? "kept" : "off", wanted.timeSyncHalveGap ? "half the lead" : "the whole lead");
	return applied;
}
