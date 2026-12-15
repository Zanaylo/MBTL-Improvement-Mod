#include "Replay/ReplayListMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

namespace List = GameOffsets::ReplayList;

ReplayListAddresses g_addresses;

bool IsPlaySite(const uint8_t* at)
{
	return at[0] == 0xE8 && at[5] == 0xA1 && at[10] == 0xFF && at[11] == 0x05 && at[16] == 0xA3 && at[21] == 0xA1 &&
		at[26] == 0xA3 && ImageScanner::CallTargetOf(at) != nullptr &&
		ImageScanner::InData(ImageScanner::ReadDword(at + List::kPlayCounterAt));
}

std::vector<uint8_t*> PlaySites()
{
	std::vector<uint8_t*> sites;
	const ImageSection code = ImageScanner::Code();

	for (size_t i = 0; i + List::kPlaySiteLength <= code.size; ++i)
	{
		if (IsPlaySite(code.begin + i))
			sites.push_back(code.begin + i);
	}

	return sites;
}

bool Agree(const std::vector<uint8_t*>& sites)
{
	return std::all_of(sites.begin(), sites.end(), [&](const uint8_t* site)
	{
		return ImageScanner::CallTargetOf(site) == ImageScanner::CallTargetOf(sites.front()) &&
			std::memcmp(site + 5, sites.front() + 5, List::kPlaySiteLength - 5) == 0;
	});
}

uintptr_t ListObject(const uint8_t* listStep)
{
	const size_t length = ImageScanner::FunctionLength(listStep);

	for (size_t i = 0; i + sizeof(List::kLoadList) + sizeof(uint32_t) <= length; ++i)
	{
		if (std::memcmp(listStep + i, List::kLoadList, sizeof(List::kLoadList)) != 0)
			continue;

		const uintptr_t address = ImageScanner::ReadDword(listStep + i + sizeof(List::kLoadList));
		return ImageScanner::InData(address) ? address : 0;
	}

	return 0;
}

void ResolvePlay()
{
	const std::vector<uint8_t*> sites = PlaySites();

	if (sites.empty() || !Agree(sites))
	{
		LOG("ReplayListMap: %u place(s) start a replay and they do not agree", static_cast<unsigned>(sites.size()));
		return;
	}

	const uint8_t* const site = sites.front();
	g_addresses.play = ImageScanner::CallTargetOf(site);
	g_addresses.inputsChosen = ImageScanner::ReadDword(site + List::kPlayInputsChosenAt);
	g_addresses.playCounter = ImageScanner::ReadDword(site + List::kPlayCounterAt);
	g_addresses.inputsShown = ImageScanner::ReadDword(site + List::kPlayInputsShownAt);
	g_addresses.guideChosen = ImageScanner::ReadDword(site + List::kPlayGuideChosenAt);
	g_addresses.guideShown = ImageScanner::ReadDword(site + List::kPlayGuideShownAt);

	for (uint8_t* place : sites)
	{
		uint8_t* const function = ImageScanner::FunctionStart(place);
		const bool isCalledDirectly = !ImageScanner::CallersOf(function).empty();

		if (isCalledDirectly)
		{
			g_addresses.listStep = function;
			g_addresses.list = ListObject(function);
			continue;
		}

		const std::vector<uint8_t*> calls = ImageScanner::CallSequence(function);

		if (!calls.empty())
			g_addresses.stopMusic = calls.front();
	}
}

uintptr_t AutoSaveFlags()
{
	for (const uint8_t* next :
		ImageScanner::FindBytes(ImageScanner::Code(), List::kAutoSaveNext, sizeof(List::kAutoSaveNext)))
	{
		const uint8_t* const room = next - List::kAutoSaveNextAt;

		if (std::memcmp(room, List::kAutoSaveRoom, sizeof(List::kAutoSaveRoom)) != 0)
			continue;

		const uintptr_t last = ImageScanner::ReadDword(room + sizeof(List::kAutoSaveRoom));
		return ImageScanner::InData(last) ? last - (List::kAutoSaveKinds - 1) : 0;
	}

	return 0;
}

void ResolveResult()
{
	g_addresses.autoSave = AutoSaveFlags();

	if (g_addresses.autoSave == 0)
		return;

	const auto* const roomFlag = reinterpret_cast<const uint8_t*>(g_addresses.autoSave + List::kAutoSaveKinds - 1);

	for (uint8_t* function : ImageScanner::FunctionsReferencing({ const_cast<uint8_t*>(roomFlag) }))
	{
		if (ImageScanner::FunctionLength(function) >= List::kResultStepLeastBytes)
			g_addresses.resultStep = function;
	}
}

bool Check(const char* name, uintptr_t address)
{
	Anchors::Record(name, address, "replay files");

	if (address == 0)
		LOG("ReplayListMap: %s was not found in this game version", name);

	return address != 0;
}

bool Check(const char* name, const uint8_t* function)
{
	return Check(name, reinterpret_cast<uintptr_t>(function));
}

}

bool ReplayListMap::Initialize()
{
	if (!ImageScanner::Initialize())
		return false;

	ResolvePlay();
	ResolveResult();

	bool all = true;
	all &= Check("Replay start", g_addresses.play);
	all &= Check("Replay list step", g_addresses.listStep);
	all &= Check("Replay list", g_addresses.list);
	all &= Check("Menu music stop", g_addresses.stopMusic);
	all &= Check("Replay auto save options", g_addresses.autoSave);
	all &= Check("Result screen step", g_addresses.resultStep);
	return all;
}

bool ReplayListMap::CanPlay()
{
	return g_addresses.play != nullptr && g_addresses.listStep != nullptr && g_addresses.list != 0 &&
		g_addresses.stopMusic != nullptr;
}

bool ReplayListMap::CanAutoSave()
{
	return g_addresses.autoSave != 0 && g_addresses.resultStep != nullptr;
}

const ReplayListAddresses& ReplayListMap::Addresses()
{
	return g_addresses;
}
