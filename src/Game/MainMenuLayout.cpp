#include "Game/MainMenuLayout.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Training/QuickTraining.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

namespace Menu = GameOffsets::MainMenu;

constexpr size_t kPromptCapacity = 512;
constexpr const char* kFastTrainingPrompt = " %SQUARE%Fast Training";

using MainMenuInput_t = int(__cdecl*)();
using FetchMenuPad_t = void(__thiscall*)(void* out);

struct MenuAnchors
{
	uint8_t* inputFn = nullptr;
	uint8_t* fetchPadFn = nullptr;
	uintptr_t mainMenuPtr = 0;
	uintptr_t mainMenuState = 0;
	uintptr_t dialogActive = 0;
};

MenuAnchors g_anchors;
MainMenuInput_t g_inputOriginal = nullptr;
FetchMenuPad_t g_fetchPadOriginal = nullptr;

bool g_installed = false;
bool g_inMainMenuInput = false;
const char* g_gamePrompt = nullptr;
char g_prompt[kPromptCapacity] = {};
char g_status[160] = "not initialized";

bool InReadOnlyData(uintptr_t address)
{
	const ImageSection rdata = ImageScanner::ReadOnlyData();
	if (rdata.begin == nullptr || rdata.size == 0)
		return false;

	const uintptr_t begin = reinterpret_cast<uintptr_t>(rdata.begin);
	return address >= begin && address < begin + rdata.size;
}

bool IsOnMainMenuRoot()
{
	if (!g_installed || !QuickTraining::IsAvailable() || SceneWatch::Current() != Menu::kSceneMainMenu)
		return false;

	uint32_t obj = 0;
	uint32_t state = 0;
	uint32_t dialog = 0;
	if (!TryRead(g_anchors.mainMenuPtr, obj) || obj == 0)
		return false;

	if (!TryRead(g_anchors.mainMenuState, state) || state != Menu::kStateReady)
		return false;

	if (g_anchors.dialogActive != 0 && TryRead(g_anchors.dialogActive, dialog) && dialog != 0)
		return false;

	uint8_t ready = 0;
	uint32_t level = 0;
	if (!TryRead(static_cast<uintptr_t>(obj) + Menu::kObjReadyFlag, ready) || ready != 1)
		return false;

	return TryRead(static_cast<uintptr_t>(obj) + Menu::kObjLevel, level) && level == 0;
}

void ShowGamePrompt(uintptr_t slot)
{
	TryWrite(slot, g_gamePrompt);
	g_gamePrompt = nullptr;
}

void ShowFastTrainingPrompt(uintptr_t slot, const char* gamePrompt)
{
	g_gamePrompt = gamePrompt;
	sprintf_s(g_prompt, "%s%s", gamePrompt, kFastTrainingPrompt);
	TryWrite(slot, static_cast<const char*>(g_prompt));
}

void UpdatePrompt()
{
	uint32_t menu = 0;
	if (!TryRead(g_anchors.mainMenuPtr, menu) || menu == 0)
		return;

	const uintptr_t slot = static_cast<uintptr_t>(menu) + Menu::kObjPromptText;
	const char* shown = nullptr;
	if (!TryRead(slot, shown) || shown == nullptr)
		return;

	const bool ours = shown == g_prompt;
	const bool wanted = IsOnMainMenuRoot();

	if (ours && !wanted)
		ShowGamePrompt(slot);
	else if (!ours && wanted)
		ShowFastTrainingPrompt(slot, shown);
}

bool FastTrainingPressed(const uint8_t* pad)
{
	return (pad[Menu::kPadButtons + Menu::kButtonFastTraining] & Menu::kPadTriggered) != 0;
}

void __fastcall HookedFetchMenuPad(void* out, void*)
{
	g_fetchPadOriginal(out);

	if (!g_inMainMenuInput || out == nullptr || !IsOnMainMenuRoot())
		return;

	uint8_t* const pad = static_cast<uint8_t*>(out);
	if (!FastTrainingPressed(pad))
		return;

	pad[Menu::kPadDirection] = 0;
	std::memset(pad + Menu::kPadButtons, 0, Menu::kPadButtonCount);
	QuickTraining::LaunchFromMainMenu();
}

int __cdecl HookedMainMenuInput()
{
	g_inMainMenuInput = true;
	const int result = g_inputOriginal();
	g_inMainMenuInput = false;
	UpdatePrompt();
	return result;
}

bool ResolveMenuAnchors()
{
	const std::vector<uint8_t*> lineFns = ImageScanner::FunctionsReferencing(
		ImageScanner::FindString(Menu::kLineAnchor));

	uint8_t* lineHelper = nullptr;
	for (uint8_t* fn : lineFns)
	{
		const size_t len = ImageScanner::FunctionLength(fn);
		for (size_t i = 0; i + 14 <= len; ++i)
		{
			if (std::memcmp(fn + i, Menu::kTablePush, sizeof(Menu::kTablePush)) == 0 &&
				std::memcmp(fn + i + 7, Menu::kTablePush, sizeof(Menu::kTablePush)) == 0)
			{
				const uintptr_t yAddr = ImageScanner::ReadDword(fn + i + 3);
				const uintptr_t xAddr = ImageScanner::ReadDword(fn + i + 10);
				if (yAddr == xAddr + 4 && (ImageScanner::InData(xAddr) || InReadOnlyData(xAddr)))
				{
					lineHelper = fn;
					break;
				}
			}
		}
		if (lineHelper != nullptr)
			break;
	}

	if (lineHelper == nullptr)
	{
		LOG("MainMenuLayout: could not resolve lineHelper");
		return false;
	}

	for (uint8_t* caller : ImageScanner::CallerFunctions(lineHelper))
	{
		const size_t len = ImageScanner::FunctionLength(caller);
		if (!ImageScanner::Contains(caller, len, Menu::kCmpUp, sizeof(Menu::kCmpUp)))
			continue;

		g_anchors.inputFn = caller;

		const std::vector<uint8_t*> calls = ImageScanner::CallSequence(caller);
		if (!calls.empty() && ImageScanner::ReturnsWith(calls.front(), 0))
			g_anchors.fetchPadFn = calls.front();

		for (size_t i = 0; i + 15 <= len; ++i)
		{
			if (g_anchors.dialogActive == 0 && caller[i] == 0x83 && caller[i + 1] == 0x3D && caller[i + 6] == 0x00 &&
				i < 0x70)
			{
				const uintptr_t addr = ImageScanner::ReadDword(caller + i + 2);
				if (ImageScanner::InData(addr))
					g_anchors.dialogActive = addr;
			}

			if (g_anchors.mainMenuPtr == 0 &&
				std::memcmp(caller + i, Menu::kLoadEsiGlobal, sizeof(Menu::kLoadEsiGlobal)) == 0 && i < 0x90)
			{
				const uintptr_t addr = ImageScanner::ReadDword(caller + i + 2);
				if (ImageScanner::InData(addr))
					g_anchors.mainMenuPtr = addr;
			}

			if (g_anchors.mainMenuState == 0 && caller[i] == 0xC7 && caller[i + 1] == 0x05 &&
				ImageScanner::ReadDword(caller + i + 6) == Menu::kStateFadeLaunch)
			{
				const uintptr_t addr = ImageScanner::ReadDword(caller + i + 2);
				if (ImageScanner::InData(addr))
					g_anchors.mainMenuState = addr;
			}
		}
		break;
	}

	if (g_anchors.inputFn == nullptr || g_anchors.fetchPadFn == nullptr ||
		g_anchors.mainMenuPtr == 0 || g_anchors.mainMenuState == 0)
	{
		LOG("MainMenuLayout: incomplete anchors (in=%p pad=%p ptr=0x%X state=0x%X)",
			g_anchors.inputFn, g_anchors.fetchPadFn,
			static_cast<unsigned>(g_anchors.mainMenuPtr), static_cast<unsigned>(g_anchors.mainMenuState));
		return false;
	}

	Anchors::Record("MainMenu input", reinterpret_cast<uintptr_t>(g_anchors.inputFn), "fast training shortcut");
	Anchors::Record("MainMenu pad fetch", reinterpret_cast<uintptr_t>(g_anchors.fetchPadFn), "fast training shortcut");
	return true;
}

}

bool MainMenuLayout::Install()
{
	if (g_installed)
		return true;

	if (!ImageScanner::Initialize() || !ResolveMenuAnchors())
	{
		sprintf_s(g_status, "main menu anchors unavailable in this game version");
		return false;
	}

	bool ok = HookManager::CreateAndEnableHook(g_anchors.inputFn,
		reinterpret_cast<void*>(&HookedMainMenuInput),
		reinterpret_cast<void**>(&g_inputOriginal), "MainMenuLayout::Input");

	ok = ok && HookManager::CreateAndEnableHook(g_anchors.fetchPadFn,
		reinterpret_cast<void*>(&HookedFetchMenuPad),
		reinterpret_cast<void**>(&g_fetchPadOriginal), "MainMenuLayout::FetchPad");

	if (!ok)
	{
		sprintf_s(g_status, "could not hook MainMenu functions");
		return false;
	}

	g_installed = true;
	sprintf_s(g_status, "ready");
	LOG("MainMenuLayout: ready (in=%p pad=%p)", g_anchors.inputFn, g_anchors.fetchPadFn);
	return true;
}

bool MainMenuLayout::IsAvailable()
{
	return g_installed;
}

const char* MainMenuLayout::StatusText()
{
	return g_status;
}
