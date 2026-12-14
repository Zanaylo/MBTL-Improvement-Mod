#include "Training/Dummy/TrainingInputMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <vector>

namespace {

namespace Dummy = GameOffsets::Dummy;
namespace Input = GameOffsets::Input;

TrainingInputAddresses g_addresses;

uintptr_t ResolveCharaInputOffset()
{
	const uint8_t* const native = ImageScanner::NativeFunction(Input::kStickNative);
	if (native == nullptr)
		return 0;

	const size_t length = ImageScanner::FunctionLength(native);
	std::vector<uintptr_t> offsets;

	for (size_t i = 0; i + Input::kLoadLeverLength <= length; ++i)
	{
		if (std::memcmp(native + i, Input::kLoadLeverByte, sizeof(Input::kLoadLeverByte)) != 0)
			continue;
		if ((native[i + sizeof(Input::kLoadLeverByte)] & Input::kLoadLeverModRmMask) != Input::kLoadLeverModRm)
			continue;

		const uintptr_t lever = ImageScanner::ReadDword(native + i + Input::kLoadLeverOffsetAt);
		if (lever >= Input::kLeverShift / 8 && std::find(offsets.begin(), offsets.end(), lever) == offsets.end())
			offsets.push_back(lever);
	}

	return offsets.size() == 1 ? offsets.front() - Input::kLeverShift / 8 : 0;
}

uint8_t* ResolvePlayerInputFunction(uintptr_t inputOffset)
{
	if (inputOffset == 0)
		return nullptr;

	uint8_t pattern[6] = { Dummy::kStoreCharaInput[0], Dummy::kStoreCharaInput[1] };
	const auto off = static_cast<uint32_t>(inputOffset);
	std::memcpy(pattern + 2, &off, sizeof(off));

	std::set<uint8_t*> candidates;
	for (uint8_t* hit : ImageScanner::FindBytes(ImageScanner::Code(), pattern, sizeof(pattern)))
	{
		for (size_t back = 5; back <= Dummy::kCallSearchBack; ++back)
		{
			uint8_t* const target = ImageScanner::CallTargetOf(hit - back);
			if (target != nullptr)
			{
				candidates.insert(target);
				break;
			}
		}
	}

	if (candidates.size() != 1)
	{
		LOG("TrainingInputMap: resolvePlayerInput has %u candidate(s), expected 1",
			static_cast<unsigned>(candidates.size()));
		return nullptr;
	}

	return *candidates.begin();
}

void InspectResolvePlayerInput(const uint8_t* fn)
{
	if (fn == nullptr)
		return;

	const size_t length = ImageScanner::FunctionLength(fn);
	std::set<uintptr_t> padSlots;
	std::set<uintptr_t> recorders;

	for (size_t i = 0; i + 7 <= length; ++i)
	{
		if (std::memcmp(fn + i, Dummy::kLoadPadSlot, sizeof(Dummy::kLoadPadSlot)) == 0)
		{
			const uintptr_t addr = ImageScanner::ReadDword(fn + i + sizeof(Dummy::kLoadPadSlot));
			if (ImageScanner::InData(addr))
				padSlots.insert(addr);
		}

		if (fn[i] == Dummy::kLoadEaxGlobal && i + 16 <= length)
		{
			const uintptr_t addr = ImageScanner::ReadDword(fn + i + 1);
			if (ImageScanner::InData(addr) &&
				ImageScanner::Contains(fn + i + 5, 11, Dummy::kCompareModePlay, sizeof(Dummy::kCompareModePlay)))
			{
				recorders.insert(addr);
			}
		}
	}

	if (padSlots.size() == 1)
		g_addresses.inputPadSlots = *padSlots.begin();
	else
		LOG("TrainingInputMap: inputPadSlots has %u candidate(s)", static_cast<unsigned>(padSlots.size()));

	if (recorders.size() == 1)
		g_addresses.recorder = *recorders.begin();
	else
		LOG("TrainingInputMap: recorder has %u candidate(s)", static_cast<unsigned>(recorders.size()));
}

uint8_t* ResolveStartRecording()
{
	const std::vector<uint8_t*> hits = ImageScanner::FindBytes(
		ImageScanner::Code(), Dummy::kSlotSpanImul, sizeof(Dummy::kSlotSpanImul));

	if (hits.size() != 1)
	{
		LOG("TrainingInputMap: startRecording anchor has %u hit(s), expected 1",
			static_cast<unsigned>(hits.size()));
		return nullptr;
	}

	return ImageScanner::FunctionStart(hits.front());
}

uintptr_t ScanEnemyStatusIn(const uint8_t* fn)
{
	if (fn == nullptr)
		return 0;

	const size_t length = ImageScanner::FunctionLength(fn);
	std::set<uintptr_t> candidates;

	for (size_t i = 0; i + 8 <= length; ++i)
	{
		if (fn[i] != Dummy::kLoadEaxGlobal)
			continue;

		const uintptr_t addr = ImageScanner::ReadDword(fn + i + 1);
		if (!ImageScanner::InData(addr))
			continue;

		if (std::memcmp(fn + i + 5, Dummy::kCompareEnemyStatus, sizeof(Dummy::kCompareEnemyStatus)) == 0)
			candidates.insert(addr);
	}

	return candidates.size() == 1 ? *candidates.begin() : 0;
}

uintptr_t ResolveEnemyStatus(const uint8_t* startRecording)
{
	if (startRecording == nullptr)
		return 0;

	std::set<uintptr_t> found;

	for (uint8_t* caller : ImageScanner::CallerFunctions(startRecording))
	{
		for (uint8_t* callee : ImageScanner::CallTargets(caller))
		{
			if (const uintptr_t direct = ScanEnemyStatusIn(callee))
				found.insert(direct);

			for (uint8_t* nested : ImageScanner::CallTargets(callee))
			{
				if (const uintptr_t indirect = ScanEnemyStatusIn(nested))
					found.insert(indirect);
			}
		}
	}

	if (found.size() != 1)
	{
		LOG("TrainingInputMap: enemyStatus has %u candidate(s), expected 1",
			static_cast<unsigned>(found.size()));
		return 0;
	}

	return *found.begin();
}

}

bool TrainingInputMap::Initialize()
{
	if (!ImageScanner::Initialize())
		return false;

	g_addresses.charaInputOffset = ResolveCharaInputOffset();
	g_addresses.resolvePlayerInput = ResolvePlayerInputFunction(g_addresses.charaInputOffset);
	InspectResolvePlayerInput(g_addresses.resolvePlayerInput);
	g_addresses.startRecording = ResolveStartRecording();
	g_addresses.enemyStatus = ResolveEnemyStatus(g_addresses.startRecording);

	Anchors::Record("Resolve player input", reinterpret_cast<uintptr_t>(g_addresses.resolvePlayerInput),
		"player control and dummy script");
	Anchors::Record("Input pad slots", g_addresses.inputPadSlots, "player control routing");
	Anchors::Record("Dummy recorder", g_addresses.recorder, "dummy recording slots");
	Anchors::Record("Start recording", reinterpret_cast<uintptr_t>(g_addresses.startRecording),
		"recording lead-in");
	Anchors::Record("Dummy enemy status", g_addresses.enemyStatus, "dummy controller mode");

	return g_addresses.resolvePlayerInput != nullptr;
}

const TrainingInputAddresses& TrainingInputMap::Addresses()
{
	return g_addresses;
}
