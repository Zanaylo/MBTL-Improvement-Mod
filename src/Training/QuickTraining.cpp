#include "Training/QuickTraining.h"

#include "Core/interfaces.h"
#include "Core/Settings.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Game/SceneMap.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Overlay/Hud/Toast.h"
#include "Palette/Characters.h"
#include "Training/BattleMap.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"
#include "Training/TickListener.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

namespace {

namespace Battle = GameOffsets::Battle;
namespace Menu = GameOffsets::MainMenu;

using MainMenuLaunch_t = int(__cdecl*)();
using TeamInit_t = void(__thiscall*)(void* team, int flag);
using InitSlot_t = void(__cdecl*)();
using FadeOut_t = void(__cdecl*)(int unused);

struct QuickAnchors
{
	uint8_t* mainMenuLaunch = nullptr;
	uint8_t* fadeOut = nullptr;
	uintptr_t mainMenuPtr = 0;
	uintptr_t mainMenuState = 0;
	uintptr_t transitionFlag = 0;
	uintptr_t preBattleFlagA = 0;
	uintptr_t preBattleFlagB = 0;
	uintptr_t stageGlobal = 0;
	uintptr_t charaMirror = 0;
	uintptr_t battleSlotBase = 0;
	TeamInit_t teamInit = nullptr;
};

constexpr const char* kSettingsSection = "Training";
constexpr int kSides = 2;

struct Matchup
{
	int chara[kSides] = {};
	int colour[kSides] = {};
	int stage = 0;
};

QuickAnchors g_anchors;
MainMenuLaunch_t g_launchOriginal = nullptr;
bool g_installed = false;
std::atomic<bool> g_armed{ false };
char g_status[160] = "not initialized";

int ClampChara(int value)
{
	if (value < 0)
		return 0;
	if (value >= Characters::kCount)
		return Characters::kCount - 1;
	return value;
}

int ClampColour(int value)
{
	if (value < 0)
		return 0;
	if (value >= 42)
		return 41;
	return value;
}

int ClampStage(int value)
{
	if (value < 0)
		return 0;
	if (value > 63)
		return 63;
	return value;
}

bool ReadRunningMatchup(Matchup& out)
{
	const BattleAddresses& battle = BattleMap::Addresses();
	if (battle.teams == 0 || battle.teamStride == 0 || g_anchors.stageGlobal == 0)
		return false;

	for (int side = 0; side < kSides; ++side)
	{
		const uintptr_t team = battle.teams + static_cast<uintptr_t>(side) * battle.teamStride;
		out.chara[side] = GameState::LoadedCharacter(side);
		if (!TryRead(team + Menu::kTeamColour, out.colour[side]))
			return false;

		if (out.chara[side] != ClampChara(out.chara[side]) || out.colour[side] != ClampColour(out.colour[side]))
			return false;
	}

	return TryRead(g_anchors.stageGlobal, out.stage) && out.stage == ClampStage(out.stage);
}

void Remember(int& setting, const char* key, int value)
{
	if (setting == value)
		return;

	setting = value;
	Settings::SaveInt(kSettingsSection, key, value);
}

class MatchupMemory : public ITickListener
{
public:
	void OnBattleTick() override
	{
		if (!GameState::IsTraining() || GameState::IsReplay())
			return;

		Matchup running;
		if (!ReadRunningMatchup(running))
			return;

		Remember(g_settings.quickTrainingP1Chara, "QuickTrainingP1Chara", running.chara[0]);
		Remember(g_settings.quickTrainingP2Chara, "QuickTrainingP2Chara", running.chara[1]);
		Remember(g_settings.quickTrainingP1Colour, "QuickTrainingP1Colour", running.colour[0]);
		Remember(g_settings.quickTrainingP2Colour, "QuickTrainingP2Colour", running.colour[1]);
		Remember(g_settings.quickTrainingStage, "QuickTrainingStage", running.stage);
	}
};

MatchupMemory g_matchupMemory;

void ApplyConfiguredMatchup()
{
	const BattleAddresses& battle = BattleMap::Addresses();
	const SceneAddresses& scenes = SceneMap::Addresses();
	if (battle.teams == 0 || battle.teamStride == 0 || scenes.sceneId == 0)
		return;

	const int p1Chara = ClampChara(g_settings.quickTrainingP1Chara);
	const int p2Chara = ClampChara(g_settings.quickTrainingP2Chara);
	const int p1Colour = ClampColour(g_settings.quickTrainingP1Colour);
	int p2Colour = ClampColour(g_settings.quickTrainingP2Colour);
	if (p1Chara == p2Chara && p1Colour == p2Colour)
		p2Colour = (p2Colour + 1) % 10;

	const int stage = ClampStage(g_settings.quickTrainingStage);

	const int charas[2] = { p1Chara, p2Chara };
	const int colours[2] = { p1Colour, p2Colour };

	for (int side = 0; side < 2; ++side)
	{
		const uintptr_t team = battle.teams + static_cast<uintptr_t>(side) * battle.teamStride;
		if (g_anchors.teamInit != nullptr)
			g_anchors.teamInit(reinterpret_cast<void*>(team), 1);

		const uint32_t one = 1;
		const uint32_t zero = 0;
		const uint32_t chara = static_cast<uint32_t>(charas[side]);
		const uint32_t colour = static_cast<uint32_t>(colours[side]);

		TryWrite(team + Menu::kTeamActive, one);
		TryWrite(team + Menu::kTeamChara, chara);
		TryWrite(team + Menu::kTeamColour, colour);
		TryWrite(team + Menu::kTeamStyle, zero);
		TryWrite(team + Menu::kTeamPalette, colour);

		if (g_anchors.charaMirror != 0)
			TryWrite(g_anchors.charaMirror + static_cast<uintptr_t>(side) * Menu::kCharaMirrorStride, chara);

		if (g_anchors.battleSlotBase != 0)
		{
			const uintptr_t slot = g_anchors.battleSlotBase + static_cast<uintptr_t>(side) * Menu::kBattleSlotStride;
			const uint32_t none = 0xFFFFFFFFu;
			const uint32_t slotSide = static_cast<uint32_t>(side);
			TryWrite(slot + 0x00, zero);
			TryWrite(slot + 0x04, colour);
			TryWrite(slot + 0x08, chara);
			TryWrite(slot + 0x0C, zero);
			TryWrite(slot + 0x10, slotSide);
			TryWrite(slot + 0x14, none);
			TryWrite(slot + 0x18, zero);
		}
	}

	if (g_anchors.stageGlobal != 0)
	{
		const uint32_t stageVal = static_cast<uint32_t>(stage);
		TryWrite(g_anchors.stageGlobal, stageVal);
	}

	const uint32_t preBattle = Menu::kScenePreBattle;
	const uint32_t one = 1;
	const uint32_t zero = 0;

	TryWrite(scenes.sceneId, preBattle);
	if (g_anchors.transitionFlag != 0)
		TryWrite(g_anchors.transitionFlag, one);
	if (g_anchors.preBattleFlagA != 0)
		TryWrite(g_anchors.preBattleFlagA, zero);
	if (g_anchors.preBattleFlagB != 0)
		TryWrite(g_anchors.preBattleFlagB, zero);

	Toast::Show(ToastKind::Info, "Fast Training", "%s vs %s",
		Characters::Name(p1Chara), Characters::Name(p2Chara));
	LOG("QuickTraining: launched P1=%d(c%d) vs P2=%d(c%d) stage=%d -> Scene 15",
		p1Chara, p1Colour, p2Chara, p2Colour, stage);
}

int __cdecl HookedMainMenuLaunch()
{
	const int result = g_launchOriginal();

	if (!g_armed.load(std::memory_order_acquire))
		return result;

	const SceneAddresses& scenes = SceneMap::Addresses();
	const BattleAddresses& battle = BattleMap::Addresses();

	uint32_t sceneId = 0;
	uint32_t mode = 0;
	if (scenes.sceneId != 0 && battle.battleInfo != 0 &&
		TryRead(scenes.sceneId, sceneId) && sceneId == Menu::kSceneCharaSelect &&
		TryRead(battle.battleInfo + Battle::kMode, mode) && mode == Battle::kModeTraining)
	{
		g_armed.store(false, std::memory_order_release);
		ApplyConfiguredMatchup();
	}

	return result;
}

bool ResolveMainMenuLaunch()
{
	const BattleAddresses& battle = BattleMap::Addresses();
	const SceneAddresses& scenes = SceneMap::Addresses();
	if (battle.battleInfo == 0 || scenes.sceneId == 0)
		return false;

	const uintptr_t modeAddr = battle.battleInfo + Battle::kMode;
	uint8_t modeStore[10] = { 0xC7, 0x05 };
	const auto mode32 = static_cast<uint32_t>(modeAddr);
	const uint32_t modeVal = Battle::kModeTraining;
	std::memcpy(modeStore + 2, &mode32, 4);
	std::memcpy(modeStore + 6, &modeVal, 4);

	uint8_t sceneStore[10] = { 0xC7, 0x05 };
	const auto scene32 = static_cast<uint32_t>(scenes.sceneId);
	const uint32_t cselVal = Menu::kSceneCharaSelect;
	std::memcpy(sceneStore + 2, &scene32, 4);
	std::memcpy(sceneStore + 6, &cselVal, 4);

	std::vector<uint8_t*> launchCandidates;
	for (uint8_t* hit : ImageScanner::FindBytes(ImageScanner::Code(), modeStore, sizeof(modeStore)))
	{
		if (!ImageScanner::Contains(hit, 0x28, sceneStore, sizeof(sceneStore)))
			continue;

		uint8_t* const fn = ImageScanner::FunctionStart(hit);
		if (fn == nullptr)
			continue;

		const size_t len = ImageScanner::FunctionLength(fn);
		// MainMenuLaunch reads [mainMenuPtr]+0x08 and dispatches via a 24-case jump table.
		const uint8_t actionCmp[] = { 0x8B, 0x41, 0x08, 0x8B, 0x31, 0x83, 0xF8, 0x17 };
		if (ImageScanner::Contains(fn, len, actionCmp, sizeof(actionCmp)))
			launchCandidates.push_back(fn);
	}

	if (launchCandidates.size() != 1)
	{
		LOG("QuickTraining: MainMenuLaunch has %u candidate(s), expected 1",
			static_cast<unsigned>(launchCandidates.size()));
		return false;
	}

	g_anchors.mainMenuLaunch = launchCandidates.front();

	const size_t len = ImageScanner::FunctionLength(g_anchors.mainMenuLaunch);
	for (size_t i = 0; i + 10 <= len; ++i)
	{
		if (g_anchors.mainMenuPtr == 0 &&
			g_anchors.mainMenuLaunch[i] == 0x8B && g_anchors.mainMenuLaunch[i + 1] == 0x0D)
		{
			const uintptr_t addr = ImageScanner::ReadDword(g_anchors.mainMenuLaunch + i + 2);
			if (ImageScanner::InData(addr) &&
				i + 12 <= len && g_anchors.mainMenuLaunch[i + 6] == 0x8B && g_anchors.mainMenuLaunch[i + 7] == 0x81)
			{
				g_anchors.mainMenuPtr = addr;
			}
		}

		if (g_anchors.transitionFlag == 0 &&
			std::memcmp(g_anchors.mainMenuLaunch + i, sceneStore, sizeof(sceneStore)) == 0 &&
			i + 20 <= len &&
			g_anchors.mainMenuLaunch[i + 10] == 0xC7 && g_anchors.mainMenuLaunch[i + 11] == 0x05)
		{
			const uintptr_t addr = ImageScanner::ReadDword(g_anchors.mainMenuLaunch + i + 12);
			if (ImageScanner::InData(addr))
				g_anchors.transitionFlag = addr;
		}
	}

	// Resolve MainMenuState and FadeOut from MainMenuInput (anchor via mainmenu_line000).
	const std::vector<uint8_t*> lineRefs = ImageScanner::FunctionsReferencing(
		ImageScanner::FindString(Menu::kLineAnchor));

	for (uint8_t* fn : lineRefs)
	{
		for (uint8_t* caller : ImageScanner::CallerFunctions(fn))
		{
			const size_t callerLen = ImageScanner::FunctionLength(caller);
			if (!ImageScanner::Contains(caller, callerLen, Menu::kCmpUp, sizeof(Menu::kCmpUp)))
				continue;

			for (size_t i = 0; i + 15 <= callerLen; ++i)
			{
				if (caller[i] == 0xE8 && caller[i + 5] == 0xC7 && caller[i + 6] == 0x05 &&
					ImageScanner::ReadDword(caller + i + 11) == Menu::kStateFadeLaunch)
				{
					uint8_t* const fadeTarget = ImageScanner::CallTargetOf(caller + i);
					const uintptr_t stateAddr = ImageScanner::ReadDword(caller + i + 7);
					if (fadeTarget != nullptr && ImageScanner::InData(stateAddr))
					{
						g_anchors.fadeOut = fadeTarget;
						g_anchors.mainMenuState = stateAddr;
						break;
					}
				}
			}
		}
	}

	return g_anchors.mainMenuLaunch != nullptr && g_anchors.mainMenuPtr != 0 && g_anchors.mainMenuState != 0;
}

bool ResolveStandbyHelpers()
{
	const BattleAddresses& battle = BattleMap::Addresses();
	const SceneAddresses& scenes = SceneMap::Addresses();
	if (battle.teams == 0 || battle.battleInfo == 0 || scenes.sceneId == 0)
		return false;

	uint8_t loadTeams[5] = { Menu::kLoadEcxImm };
	const auto teams32 = static_cast<uint32_t>(battle.teams);
	std::memcpy(loadTeams + 1, &teams32, 4);

	uint8_t modeStore[10] = { 0xC7, 0x05 };
	const auto mode32 = static_cast<uint32_t>(battle.battleInfo + Battle::kMode);
	const uint32_t modeVal = Battle::kModeTraining;
	std::memcpy(modeStore + 2, &mode32, 4);
	std::memcpy(modeStore + 6, &modeVal, 4);

	std::vector<uint8_t*> sites;
	for (uint8_t* hit : ImageScanner::FindBytes(ImageScanner::Code(), loadTeams, sizeof(loadTeams)))
	{
		if (ImageScanner::Contains(hit - 0x60, 0x60, modeStore, sizeof(modeStore)))
			sites.push_back(hit);
	}

	if (sites.size() != 1)
	{
		LOG("QuickTraining: StandbyTraining anchor has %u hit(s), expected 1", static_cast<unsigned>(sites.size()));
		return false;
	}

	const uint8_t* const base = sites.front();
	const size_t scanLen = 0x320;

	// TeamInit is the first call after mov ecx, teams + push 1.
	for (size_t i = 0; i + 40 <= 0x60; ++i)
	{
		if (base[i] == 0x6A && base[i + 1] == 0x01)
		{
			for (size_t k = i + 2; k + 5 <= 0x50; ++k)
			{
				if (base[k] == 0xE8)
				{
					uint8_t* const target = ImageScanner::CallTargetOf(base + k);
					if (target != nullptr && ImageScanner::ReturnsWith(target, 4))
					{
						g_anchors.teamInit = reinterpret_cast<TeamInit_t>(target);
						break;
					}
				}
			}
			if (g_anchors.teamInit != nullptr)
				break;
		}
	}

	// Stage global: 89 35 <stage> followed shortly by BE <battleSlot+8>.
	for (size_t i = 0x100; i + 0x20 <= scanLen; ++i)
	{
		if (std::memcmp(base + i, Menu::kStoreEsiGlobal, sizeof(Menu::kStoreEsiGlobal)) == 0)
		{
			const uintptr_t stage = ImageScanner::ReadDword(base + i + 2);
			if (!ImageScanner::InData(stage))
				continue;

			for (size_t k = 6; k + 5 <= 0x18; ++k)
			{
				if (base[i + k] == 0xBE)
				{
					const uintptr_t slotPlus8 = ImageScanner::ReadDword(base + i + k + 1);
					if (ImageScanner::InData(slotPlus8) && slotPlus8 >= 8)
					{
						g_anchors.stageGlobal = stage;
						g_anchors.battleSlotBase = slotPlus8 - 8;
						break;
					}
				}
			}
			if (g_anchors.stageGlobal != 0)
				break;
		}
	}

	// CharaMirror: B9 <mirror> right before B8 <teams + 0x2C>.
	const uint32_t team0Chara = static_cast<uint32_t>(battle.teams + Menu::kTeamChara);
	for (size_t i = 0x180; i + 0x20 <= scanLen; ++i)
	{
		if (base[i] == Menu::kLoadEcxImm &&
			base[i + 5] == 0xC7 && base[i + 12] == 0xB8 &&
			ImageScanner::ReadDword(base + i + 13) == team0Chara)
		{
			const uintptr_t mirror = ImageScanner::ReadDword(base + i + 1);
			if (ImageScanner::InData(mirror))
			{
				g_anchors.charaMirror = mirror;
				break;
			}
		}
	}

	// PreBattleFlagA / B: C7 05 <addr> 00 00 00 00 immediately after SceneId = 0x0F.
	uint8_t preBattleStore[10] = { 0xC7, 0x05 };
	const auto scene32 = static_cast<uint32_t>(scenes.sceneId);
	const uint32_t preVal = Menu::kScenePreBattle;
	std::memcpy(preBattleStore + 2, &scene32, 4);
	std::memcpy(preBattleStore + 6, &preVal, 4);

	for (size_t i = 0x200; i + 40 <= scanLen; ++i)
	{
		if (std::memcmp(base + i, preBattleStore, sizeof(preBattleStore)) != 0)
			continue;

		size_t pos = i + 10;
		for (int n = 0; n < 3 && pos + 10 <= scanLen; ++n, pos += 10)
		{
			if (base[pos] != 0xC7 || base[pos + 1] != 0x05)
				break;

			const uintptr_t addr = ImageScanner::ReadDword(base + pos + 2);
			const uint32_t val = ImageScanner::ReadDword(base + pos + 6);
			if (!ImageScanner::InData(addr))
				continue;

			if (val == 1 && g_anchors.transitionFlag == 0)
				g_anchors.transitionFlag = addr;
			else if (val == 0 && g_anchors.preBattleFlagA == 0)
				g_anchors.preBattleFlagA = addr;
			else if (val == 0 && g_anchors.preBattleFlagB == 0)
				g_anchors.preBattleFlagB = addr;
		}
		break;
	}

	return g_anchors.teamInit != nullptr && g_anchors.stageGlobal != 0;
}

}

bool QuickTraining::Install()
{
	if (g_installed)
		return true;

	SceneMap::Initialize();

	if (!ImageScanner::Initialize() || !ResolveMainMenuLaunch() || !ResolveStandbyHelpers())
	{
		sprintf_s(g_status, "fast training anchors unavailable in this game version");
		LOG("QuickTraining: %s", g_status);
		return false;
	}

	if (!HookManager::CreateAndEnableHook(g_anchors.mainMenuLaunch,
		reinterpret_cast<void*>(&HookedMainMenuLaunch),
		reinterpret_cast<void**>(&g_launchOriginal), "QuickTraining::MainMenuLaunch"))
	{
		sprintf_s(g_status, "could not hook MainMenu launch");
		return false;
	}

	Anchors::Record("MainMenu launch", reinterpret_cast<uintptr_t>(g_anchors.mainMenuLaunch), "fast training");
	Anchors::Record("Team initializer", reinterpret_cast<uintptr_t>(g_anchors.teamInit), "fast training matchup");
	Anchors::Record("Stage selection global", g_anchors.stageGlobal, "fast training stage");

	FrameStepper::AddTickListener(&g_matchupMemory);

	g_installed = true;
	sprintf_s(g_status, "ready");
	LOG("QuickTraining: ready (launch=%p teamInit=%p stage=0x%X)",
		g_anchors.mainMenuLaunch, reinterpret_cast<void*>(g_anchors.teamInit),
		static_cast<unsigned>(g_anchors.stageGlobal));
	return true;
}

bool QuickTraining::IsAvailable()
{
	return g_installed;
}

bool QuickTraining::CanLaunchNow()
{
	if (!g_installed || SceneWatch::Current() != Menu::kSceneMainMenu)
		return false;

	uint32_t obj = 0;
	uint32_t state = 0;
	if (!TryRead(g_anchors.mainMenuPtr, obj) || obj == 0)
		return false;

	return TryRead(g_anchors.mainMenuState, state) && state == Menu::kStateReady;
}

bool QuickTraining::ChooseMenuAction(uint32_t action)
{
	if (!CanLaunchNow())
		return false;

	uint32_t obj = 0;
	if (!TryRead(g_anchors.mainMenuPtr, obj) || obj == 0)
		return false;

	const uint32_t zero = 0;
	const uint32_t fadeState = Menu::kStateFadeLaunch;

	TryWrite(static_cast<uintptr_t>(obj) + Menu::kObjSide, zero);
	TryWrite(static_cast<uintptr_t>(obj) + Menu::kObjAction, action);

	if (g_anchors.fadeOut != nullptr)
		reinterpret_cast<FadeOut_t>(g_anchors.fadeOut)(0);

	TryWrite(g_anchors.mainMenuState, fadeState);
	return true;
}

bool QuickTraining::LaunchFromMainMenu()
{
	if (!ChooseMenuAction(Menu::kActionTraining))
		return false;

	g_armed.store(true, std::memory_order_release);
	return true;
}

const char* QuickTraining::StatusText()
{
	return g_status;
}
