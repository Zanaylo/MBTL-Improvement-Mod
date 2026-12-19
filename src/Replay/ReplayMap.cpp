#include "Replay/ReplayMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"
#include "Training/BattleMap.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

namespace Battle = GameOffsets::Battle;
namespace Menu = GameOffsets::PauseMenu;
namespace Replay = GameOffsets::Replay;

constexpr size_t kGlobalAt = 2;
constexpr size_t kCallLength = 5;

ReplayAddresses g_addresses;
bool g_complete = false;

template <size_t Count>
bool StartsWith(const uint8_t* at, const uint8_t (&bytes)[Count])
{
	return std::memcmp(at, bytes, Count) == 0;
}

template <size_t Count>
std::vector<uint8_t*> FindInCode(const uint8_t (&bytes)[Count])
{
	return ImageScanner::FindBytes(ImageScanner::Code(), bytes, Count);
}

bool Mentions(const uint8_t* function, uintptr_t address)
{
	const auto value = static_cast<uint32_t>(address);
	return address != 0 && ImageScanner::Contains(function, ImageScanner::FunctionLength(function),
		reinterpret_cast<const uint8_t*>(&value), sizeof(value));
}

uint8_t* OnlyOwner(const std::vector<uint8_t*>& sites)
{
	uint8_t* owner = nullptr;

	for (uint8_t* site : sites)
	{
		uint8_t* const start = ImageScanner::FunctionStart(site);

		if (start == nullptr || (owner != nullptr && owner != start))
			return nullptr;

		owner = start;
	}

	return owner;
}

uint8_t* Only(const std::vector<uint8_t*>& found)
{
	return found.size() == 1 ? found.front() : nullptr;
}

bool AgreeOn(uintptr_t& known, uintptr_t value)
{
	if (!ImageScanner::InData(value) || (known != 0 && known != value))
		return false;

	known = value;
	return true;
}

bool ResolveSeekCallers()
{
	const std::vector<uint8_t*> sites = ImageScanner::CallersOf(g_addresses.seekStep);

	for (const uint8_t* site : sites)
	{
		const uint8_t* const guard = site - Replay::kSeekGuardBack;

		if (!StartsWith(guard, Replay::kCompareGlobal) || guard[Replay::kCompareValueAt] != 0 ||
			site[-static_cast<int>(Replay::kSeekObjectBack)] != Replay::kLoadEcxImm)
		{
			return false;
		}

		if (!AgreeOn(g_addresses.createRound, ImageScanner::ReadDword(guard + kGlobalAt)) ||
			!AgreeOn(g_addresses.seek, ImageScanner::ReadDword(site - Replay::kSeekObjectBack + 1)))
		{
			return false;
		}
	}

	return !sites.empty();
}

void ResolveSeekGlobals(const uint8_t* function)
{
	for (size_t i = 0; i + Replay::kCompareLength <= Replay::kSeekHeadLength; ++i)
	{
		if (!StartsWith(function + i, Replay::kCompareGlobal))
			continue;

		const uintptr_t address = ImageScanner::ReadDword(function + i + kGlobalAt);
		const int value = function[i + Replay::kCompareValueAt];

		if (!ImageScanner::InData(address))
			continue;

		if (value == 0 && g_addresses.freeze == 0)
			g_addresses.freeze = address;
		else if (value == Replay::kModePlayback && g_addresses.mode == 0)
			g_addresses.mode = address;
		else if (value == Replay::kIntroRunning && g_addresses.introState == 0)
			g_addresses.introState = address;
	}
}

void ResolveRounds(const uint8_t* function, size_t length)
{
	constexpr size_t kRunLength = Replay::kScaleLength + Replay::kAddLength + kGlobalAt + sizeof(uint32_t);

	for (size_t i = 0; i + kRunLength <= length; ++i)
	{
		const uint8_t* const add = function + i + Replay::kScaleLength;
		const uint8_t* const load = add + Replay::kAddLength;

		if (!StartsWith(function + i, Replay::kScaleRound) || !StartsWith(add, Replay::kAddRounds) ||
			!StartsWith(load, Replay::kLoadStreams))
		{
			continue;
		}

		g_addresses.roundIndex = ImageScanner::ReadDword(function + i + kGlobalAt);
		g_addresses.roundStride = ImageScanner::ReadDword(function + i + kGlobalAt + sizeof(uint32_t));
		g_addresses.rounds = ImageScanner::ReadDword(add + kGlobalAt);
		g_addresses.streamsOffset = ImageScanner::ReadDword(load + kGlobalAt);
		return;
	}
}

uint8_t* LoadStateAfter(const uint8_t* snapshotting)
{
	for (size_t i = 0; i < Replay::kLoadStateWindow; ++i)
	{
		if (!StartsWith(snapshotting + i, Replay::kPushZeroCall))
			continue;

		uint8_t* const target = ImageScanner::CallTargetOf(snapshotting + i + sizeof(Replay::kPushZeroCall) - 1);
		return target != nullptr && ImageScanner::ReturnsWith(target, Replay::kLoadStateStackBytes) ? target : nullptr;
	}

	return nullptr;
}

void ResolveSeek()
{
	const std::vector<uint8_t*> sites = FindInCode(Replay::kSnapshottingOn);
	uint8_t* const seekStep = OnlyOwner(sites);

	if (seekStep == nullptr)
	{
		LOG("ReplayMap: the replay seek step has %u site(s) in more than one function", static_cast<unsigned>(sites.size()));
		return;
	}

	g_addresses.seekStep = seekStep;
	g_addresses.loadState = LoadStateAfter(sites.back());

	if (!ResolveSeekCallers())
		LOG("ReplayMap: the callers of the seek step do not agree on its object");

	ResolveSeekGlobals(seekStep);
	ResolveRounds(seekStep, ImageScanner::FunctionLength(seekStep));
}

void ResolveInput()
{
	uint8_t* const site = Only(FindInCode(Replay::kFeedCall));

	if (site == nullptr)
		return;

	uint8_t* const feed = ImageScanner::CallTargetOf(site + sizeof(Replay::kFeedCall) - 1);

	if (feed == nullptr || !Mentions(feed, g_addresses.mode))
		return;

	g_addresses.feedInput = feed;
	g_addresses.inputStep = Only(ImageScanner::CallerFunctions(ImageScanner::FunctionStart(site)));
}

bool DrawsReplayKeys(const uint8_t* function)
{
	return ImageScanner::Contains(function, ImageScanner::FunctionLength(function), Replay::kClearKeyDisplay,
		sizeof(Replay::kClearKeyDisplay)) && Mentions(function, g_addresses.mode);
}

void ResolveKeys(const uint8_t* update)
{
	const std::vector<uint8_t*> calls = ImageScanner::CallSequence(update);

	for (size_t i = 0; i + 1 < calls.size(); ++i)
	{
		if (!DrawsReplayKeys(calls[i]) || !Mentions(calls[i + 1], g_addresses.mode))
			continue;

		g_addresses.replayKeys = calls[i];
		g_addresses.keyGuide = calls[i + 1];
		return;
	}
}

void ResolveDecider(uintptr_t battleInfo)
{
	std::vector<uint8_t*> found;

	for (uint8_t* site : FindInCode(Replay::kDeciderHead))
	{
		uint8_t* const start = site - Replay::kCompareValueAt;

		if (StartsWith(start, Replay::kCompareGlobal) &&
			ImageScanner::ReadDword(start + kGlobalAt) == battleInfo + Battle::kNotPlayMode &&
			ImageScanner::ReadDword(site + sizeof(Replay::kDeciderHead)) == battleInfo + Battle::kMode)
		{
			found.push_back(start);
		}
	}

	g_addresses.matchDecider = Only(found);
}

void ResolveRequest(const uint8_t* update)
{
	const size_t length = ImageScanner::FunctionLength(update);
	std::vector<uint8_t*> found;

	for (size_t i = kCallLength; i + kCallLength <= length; ++i)
	{
		if (update[i - kCallLength] != Replay::kLoadEcxImm)
			continue;

		uint8_t* const target = ImageScanner::CallTargetOf(update + i);

		if (target != nullptr && std::find(found.begin(), found.end(), target) == found.end() &&
			ImageScanner::Contains(target, Replay::kTestRequestWindow, Replay::kTestRequest, sizeof(Replay::kTestRequest)))
		{
			found.push_back(target);
		}
	}

	g_addresses.consumeRequest = Only(found);
}

uint8_t* ItemPush(const uint8_t* function)
{
	for (uint8_t* callee : ImageScanner::CallTargets(function))
	{
		if (ImageScanner::ReturnsWith(callee, Menu::kPushItemStackBytes) &&
			ImageScanner::Contains(callee, ImageScanner::FunctionLength(callee), Menu::kAllocateItem,
				sizeof(Menu::kAllocateItem)))
		{
			return callee;
		}
	}

	return nullptr;
}

void ResolvePauseMenu()
{
	std::vector<uint8_t*> inputs;

	for (uint8_t* site : FindInCode(Menu::kConfirmSwitch))
	{
		if (StartsWith(site + Menu::kConfirmJumpAt, Menu::kConfirmJump))
			inputs.push_back(site);
	}

	if (uint8_t* const site = Only(inputs))
		g_addresses.pauseMenuInput = ImageScanner::FunctionStart(site);

	const uint8_t* const builder = Only(ImageScanner::FunctionsReferencing(ImageScanner::FindString(Menu::kNextRound)));

	if (builder == nullptr)
		return;

	for (uint8_t* callee : ImageScanner::CallTargets(builder))
	{
		if (!ImageScanner::ReturnsWith(callee, Menu::kAddItemStackBytes))
			continue;

		g_addresses.pushMenuItem = ItemPush(callee);

		if (g_addresses.pushMenuItem == nullptr)
			continue;

		g_addresses.pauseMenuAddItem = callee;
		return;
	}
}

void ResolvePads()
{
	const uint8_t* const site = Only(FindInCode(Replay::kPadButtons));

	if (site == nullptr)
		return;

	const uintptr_t table = ImageScanner::ReadDword(site + sizeof(Replay::kPadButtons));

	if (ImageScanner::InData(table))
		g_addresses.padButtons = table;
}

void ResolveResetInput()
{
	const uint8_t* const site = Only(FindInCode(Replay::kResetPadButtons));

	if (site == nullptr || !ImageScanner::InCode(site, Replay::kResetKeyCompareAt + 1))
		return;

	if (!StartsWith(site + Replay::kResetPadTestAt, Replay::kResetPadTest) ||
		!StartsWith(site + Replay::kResetKeyStateAt, Replay::kResetKeyState) ||
		site[Replay::kResetKeyCompareAt] != 0)
	{
		return;
	}

	const uintptr_t padReset = ImageScanner::ReadDword(site + sizeof(Replay::kResetPadButtons));
	const uintptr_t keyReset = ImageScanner::ReadDword(site + Replay::kResetKeyBindsAt);
	const uintptr_t keys = ImageScanner::ReadDword(site + Replay::kResetKeyArrayAt);

	if (!ImageScanner::InData(padReset) || !ImageScanner::InData(keyReset) || !ImageScanner::InData(keys))
		return;

	g_addresses.padResetButtons = padReset;
	g_addresses.keyResetBinds = keyReset;
	g_addresses.keyState = keys;
}

bool Check(const char* name, uintptr_t address, const char* note)
{
	Anchors::Record(name, address, note);

	if (address == 0)
		LOG("ReplayMap: %s was not found in this game version", name);

	return address != 0;
}

bool Check(const char* name, const uint8_t* function, const char* note)
{
	return Check(name, reinterpret_cast<uintptr_t>(function), note);
}

bool CheckAll()
{
	bool all = true;
	all &= Check("Replay seek step", g_addresses.seekStep, "takeover snapshot point");
	all &= Check("Battle state loader", g_addresses.loadState, "takeover restart");
	all &= Check("Replay input feed", g_addresses.feedInput, "takeover input source");
	all &= Check("Battle input step", g_addresses.inputStep, "takeover pad routing");
	all &= Check("Replay keys", g_addresses.replayKeys, "kept off during a takeover");
	all &= Check("Replay key guide", g_addresses.keyGuide, "kept off during a takeover");
	all &= Check("Match decider", g_addresses.matchDecider, "round over restarts a takeover");
	all &= Check("Round request", g_addresses.consumeRequest, "round over restarts a takeover");
	all &= Check("Pause menu input", g_addresses.pauseMenuInput, "takeover menu items");
	all &= Check("Pause menu item", g_addresses.pauseMenuAddItem, "takeover menu items");
	all &= Check("Menu item push", g_addresses.pushMenuItem, "takeover menu items");
	all &= Check("Replay mode", g_addresses.mode, "is a replay playing");
	all &= Check("Replay seek object", g_addresses.seek, "takeover snapshot");
	all &= Check("Round intro state", g_addresses.introState, "replay input gate");
	all &= Check("Battle freeze", g_addresses.freeze, "takeover standby");
	all &= Check("Round create flag", g_addresses.createRound, "round over restarts a takeover");
	all &= Check("Replay rounds", g_addresses.rounds, "replay read position");
	all &= Check("Replay round index", g_addresses.roundIndex, "replay read position");
	return all && g_addresses.roundStride != 0 && g_addresses.streamsOffset != 0;
}

}

bool ReplayMap::Initialize()
{
	if (!ImageScanner::Initialize())
		return false;

	const BattleAddresses& battle = BattleMap::Addresses();

	ResolveSeek();
	ResolveInput();
	ResolvePauseMenu();
	ResolvePads();
	ResolveResetInput();

	if (battle.battleInfo != 0)
		ResolveDecider(battle.battleInfo);

	if (battle.battleUpdate != nullptr)
	{
		ResolveKeys(battle.battleUpdate);
		ResolveRequest(battle.battleUpdate);
	}

	Anchors::Record("Pad buttons", g_addresses.padButtons, "which pad confirmed the takeover");
	Anchors::Record("Training reset binds", g_addresses.padResetButtons, "training reset restarts a takeover");
	g_complete = CheckAll();
	return g_complete;
}

bool ReplayMap::IsComplete()
{
	return g_complete;
}

const ReplayAddresses& ReplayMap::Addresses()
{
	return g_addresses;
}
