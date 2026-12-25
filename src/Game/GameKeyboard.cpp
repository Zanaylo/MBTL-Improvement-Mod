#include "Game/GameKeyboard.h"

#include "Core/Harness/InjectedKeys.h"
#include "Core/KeyboardCapture.h"
#include "Core/KeyboardFilter.h"
#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"

#include <Windows.h>

#include <cstdint>
#include <cstring>

namespace {

namespace Off = GameOffsets::Input;

using SampleKeyboard_t = void(__cdecl*)();
using GetKeyboardState_t = BOOL(WINAPI*)(PBYTE);

SampleKeyboard_t oSampleKeyboard = nullptr;
GetKeyboardState_t oGetKeyboardState = nullptr;
uint8_t* g_keys = nullptr;
KeyboardFilter g_playFilter(Off::kKeyReleased);
KeyboardFilter g_textFilter;

void __cdecl HookedSampleKeyboard()
{
	uint8_t previous[KeyboardFilter::kKeys];
	memcpy(previous, g_keys, sizeof(previous));

	oSampleKeyboard();
	InjectedKeys::MergeScanCodes(g_keys, previous);
	g_playFilter.Apply(g_keys, previous, KeyboardCapture::OwnsKeyboard());
}

constexpr int kNumpadDigits = 10;
constexpr uint8_t kKeyDown = 0x80;

// MBTL's text box converter maps '0'..'9' only and ignores VK_NUMPAD0..9.
void MirrorNumpadDigits(PBYTE state)
{
	if ((state[VK_SHIFT] & kKeyDown) != 0)
		return;

	for (int digit = 0; digit < kNumpadDigits; ++digit)
	{
		if ((state[VK_NUMPAD0 + digit] & kKeyDown) != 0)
			state['0' + digit] |= kKeyDown;
	}
}

// MBTL's own text boxes (room names) read this API, menus and battle read the DirectInput key array.
BOOL WINAPI HookedGetKeyboardState(PBYTE state)
{
	const BOOL read = oGetKeyboardState(state);

	if (read && state != nullptr)
	{
		g_textFilter.Apply(state, nullptr, KeyboardCapture::OwnsKeyboard());
		MirrorNumpadDigits(state);
	}

	return read;
}

void HookSampler()
{
	uint8_t* const site = BytePattern::FindOnly(ImageScanner::Code(), Off::kReadKeyboardDevice);

	if (site == nullptr)
	{
		LOG("GameKeyboard: the DirectInput keyboard read was not found, so typing in the mod also reaches the game");
		return;
	}

	uint8_t* const sampler = ImageScanner::FunctionStart(site);
	const uintptr_t keys = ImageScanner::ReadDword(site + Off::kReadKeyboardArrayAt);

	if (sampler == nullptr || !ImageScanner::InData(keys))
	{
		LOG("GameKeyboard: sampler %p or key array 0x%X is not usable", sampler, static_cast<unsigned>(keys));
		return;
	}

	g_keys = reinterpret_cast<uint8_t*>(keys);
	Anchors::Record("Keyboard sampler", reinterpret_cast<uintptr_t>(sampler), "keep typed keys away from the game");

	HookManager::CreateHook(sampler, reinterpret_cast<void*>(&HookedSampleKeyboard),
		reinterpret_cast<void**>(&oSampleKeyboard), "keyboard sampler");
}

}

void GameKeyboard::Install()
{
	if (!ImageScanner::Initialize())
		return;

	HookSampler();
	HookManager::CreateApiHook(L"user32.dll", "GetKeyboardState", reinterpret_cast<void*>(&HookedGetKeyboardState),
		reinterpret_cast<void**>(&oGetKeyboardState));
}
