#include "Replay/ReplayControlMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"
#include "Replay/ReplayMap.h"
#include "Training/BattleMap.h"

#include <cstring>
#include <vector>

namespace {

namespace Controls = GameOffsets::ReplayControls;
namespace Replay = GameOffsets::Replay;

ReplayControlAddresses g_addresses;
bool g_complete = false;

bool IsGlobalCompare(const uint8_t* at, int value)
{
	return std::memcmp(at, Replay::kCompareGlobal, sizeof(Replay::kCompareGlobal)) == 0 && at[Replay::kCompareValueAt] == value;
}

uintptr_t ComparedGlobal(const uint8_t* at)
{
	const uintptr_t address = ImageScanner::ReadDword(at + sizeof(Replay::kCompareGlobal));
	return ImageScanner::InData(address) ? address : 0;
}

template <size_t Count>
uint8_t* CallAfter(const uint8_t* function, const uint8_t (&bytes)[Count], size_t gap = 0)
{
	const size_t length = ImageScanner::FunctionLength(function);
	uint8_t* found = nullptr;

	for (size_t i = 0; i + Count + gap + Controls::kCallLength <= length; ++i)
	{
		if (std::memcmp(function + i, bytes, Count) != 0)
			continue;

		uint8_t* const target = ImageScanner::CallTargetOf(function + i + Count + gap);

		if (target == nullptr || (found != nullptr && found != target))
			return nullptr;

		found = target;
	}

	return found;
}

uint8_t* ResolvePrepare(const uint8_t* update)
{
	uint8_t* found = nullptr;

	for (uint8_t* caller : ImageScanner::CallerFunctions(ReplayMap::Addresses().seekStep))
	{
		const std::vector<uint8_t*> calls = ImageScanner::CallSequence(caller);

		for (size_t i = 0; i + Controls::kUpdateAfterSeek < calls.size(); ++i)
		{
			if (calls[i] != ReplayMap::Addresses().seekStep || calls[i + Controls::kUpdateAfterSeek] != update)
				continue;

			uint8_t* const prepare = calls[i + 1];

			if (found != nullptr && found != prepare)
				return nullptr;

			found = prepare;
		}
	}

	return found;
}

void ResolveRoundOver()
{
	const auto slow = static_cast<uint32_t>(ReplayMap::Addresses().seek + Replay::kSeekSlow);
	uint8_t pattern[Controls::kByteCompareLength] = { Controls::kCompareByte[0], Controls::kCompareByte[1] };
	std::memcpy(pattern + sizeof(Controls::kCompareByte), &slow, sizeof(slow));

	for (const uint8_t* site : ImageScanner::FindBytes(ImageScanner::Code(), pattern, sizeof(pattern)))
	{
		const uint8_t* const intro = site + Controls::kByteCompareLength + Controls::kShortJumpLength;
		const uint8_t* const round = intro + Replay::kCompareLength + Controls::kShortJumpLength;
		const uint8_t* const time = round + Replay::kCompareLength + Controls::kShortJumpLength;

		if (!IsGlobalCompare(intro, 0) || ComparedGlobal(intro) != ReplayMap::Addresses().introState ||
			!IsGlobalCompare(round, 0) || !IsGlobalCompare(time, 0))
		{
			continue;
		}

		g_addresses.roundOver = ComparedGlobal(round);
		g_addresses.timeOver = ComparedGlobal(time);
		return;
	}
}

void ResolvePad(const uint8_t* keys)
{
	const std::vector<uint8_t*> calls = ImageScanner::CallSequence(keys);

	if (!calls.empty())
		g_addresses.readPad = calls.front();

	const uint8_t* const confirm = CallAfter(keys, Controls::kPushPressedLoadPad, 1);

	if (confirm == nullptr)
		return;

	const size_t length = ImageScanner::FunctionLength(confirm);

	for (size_t i = 0; i + Replay::kCompareLength <= length; ++i)
	{
		if (!IsGlobalCompare(confirm + i, 0))
			continue;

		g_addresses.swapConfirm = ComparedGlobal(confirm + i);
		return;
	}
}

void ResolveGuide(const uint8_t* guide)
{
	g_addresses.guideText = CallAfter(guide, Controls::kLoadSlowLabel);
	g_addresses.drawGuide = CallAfter(guide, Controls::kLoadGuideX);

	const size_t length = ImageScanner::FunctionLength(guide);

	for (size_t i = 0; i + Replay::kCompareLength * 2 + Controls::kLongJumpLength <= length; ++i)
	{
		const uint8_t* const shown = guide + i + Replay::kCompareLength + Controls::kLongJumpLength;

		if (!IsGlobalCompare(guide + i, Replay::kModePlayback) || ComparedGlobal(guide + i) != ReplayMap::Addresses().mode ||
			!IsGlobalCompare(shown, 0))
		{
			continue;
		}

		g_addresses.guideShown = ComparedGlobal(shown);
		return;
	}
}

bool Check(const char* name, uintptr_t address)
{
	Anchors::Record(name, address, "replay controls");

	if (address == 0)
		LOG("ReplayControlMap: %s was not found in this game version", name);

	return address != 0;
}

bool Check(const char* name, const uint8_t* function)
{
	return Check(name, reinterpret_cast<uintptr_t>(function));
}

bool CheckAll()
{
	bool all = true;
	all &= Check("Battle prepare", g_addresses.prepareBattle);
	all &= Check("Pad reader", g_addresses.readPad);
	all &= Check("Confirm swap", g_addresses.swapConfirm);
	all &= Check("Round over state", g_addresses.roundOver);
	all &= Check("Time over state", g_addresses.timeOver);
	all &= Check("Guide text", g_addresses.guideText);
	all &= Check("Guide draw", g_addresses.drawGuide);
	all &= Check("Guide toggle", g_addresses.guideShown);
	return all && ReplayMap::Addresses().padButtons != 0;
}

}

bool ReplayControlMap::Initialize()
{
	const uint8_t* const update = BattleMap::Addresses().battleUpdate;

	if (!ReplayMap::IsComplete() || update == nullptr)
		return false;

	g_addresses.prepareBattle = ResolvePrepare(update);
	ResolveRoundOver();
	ResolvePad(ReplayMap::Addresses().replayKeys);
	ResolveGuide(ReplayMap::Addresses().keyGuide);

	g_complete = CheckAll();
	return g_complete;
}

bool ReplayControlMap::IsComplete()
{
	return g_complete;
}

const ReplayControlAddresses& ReplayControlMap::Addresses()
{
	return g_addresses;
}
