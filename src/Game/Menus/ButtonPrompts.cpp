#include "Game/Menus/ButtonPrompts.h"

#include "Core/XInputPads.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

namespace {

namespace Off = GameOffsets::ButtonPrompts;

enum Icon
{
	Icon_DpadOff = 0,
	Icon_DpadOn = 1,
	Icon_DpadVertical = 2,
	Icon_DpadHorizontal = 3,
	Icon_Circle = 4,
	Icon_Cross = 5,
	Icon_Triangle = 6,
	Icon_Square = 7,
	Icon_L1 = 8,
	Icon_L2 = 9,
	Icon_R1 = 11,
	Icon_R2 = 12,
	Icon_Start = 14,
	Icon_Select = 15,
	Icon_DpadUp = 20,
	Icon_DpadDown = 21,
	Icon_DpadLeft = 22,
	Icon_DpadRight = 23
};

enum MenuBind
{
	Bind_Up,
	Bind_Right,
	Bind_Down,
	Bind_Left,
	Bind_B,
	Bind_A,
	Bind_X,
	Bind_Y,
	Bind_Rb,
	Bind_Lb,
	Bind_Start,
	Bind_Back,
	Bind_Rt,
	Bind_Lt,
	Bind_Count
};

constexpr int kMaxKeysPerIcon = 4;

struct IconKeys
{
	int icon;
	int count;
	int binds[kMaxKeysPerIcon];
};

const IconKeys kIconKeys[] = {
	{ Icon_DpadOff, 4, { Bind_Up, Bind_Down, Bind_Left, Bind_Right } },
	{ Icon_DpadOn, 4, { Bind_Up, Bind_Down, Bind_Left, Bind_Right } },
	{ Icon_DpadVertical, 2, { Bind_Up, Bind_Down } },
	{ Icon_DpadHorizontal, 2, { Bind_Left, Bind_Right } },
	{ Icon_Circle, 1, { Bind_A } },
	{ Icon_Cross, 1, { Bind_B } },
	{ Icon_Triangle, 1, { Bind_Y } },
	{ Icon_Square, 1, { Bind_X } },
	{ Icon_L1, 1, { Bind_Lb } },
	{ Icon_L2, 1, { Bind_Lt } },
	{ Icon_R1, 1, { Bind_Rb } },
	{ Icon_R2, 1, { Bind_Rt } },
	{ Icon_Start, 1, { Bind_Start } },
	{ Icon_Select, 1, { Bind_Back } },
	{ Icon_DpadUp, 1, { Bind_Up } },
	{ Icon_DpadDown, 1, { Bind_Down } },
	{ Icon_DpadLeft, 1, { Bind_Left } },
	{ Icon_DpadRight, 1, { Bind_Right } },
};

struct KeycapCell
{
	uint8_t scanCode;
	uint8_t cell;
};

const KeycapCell kKeycapCells[] = {
	{ 0x0B, 0 }, { 0x02, 1 }, { 0x03, 2 }, { 0x04, 3 }, { 0x05, 4 }, { 0x06, 5 }, { 0x07, 6 }, { 0x08, 7 },
	{ 0x09, 8 }, { 0x0A, 9 }, { 0x1E, 10 }, { 0x30, 11 }, { 0x2E, 12 }, { 0x20, 13 }, { 0x12, 14 },
	{ 0x21, 15 }, { 0x22, 16 }, { 0x23, 17 }, { 0x17, 18 }, { 0x24, 19 }, { 0x25, 20 }, { 0x26, 21 },
	{ 0x32, 22 }, { 0x31, 23 }, { 0x18, 24 }, { 0x19, 25 }, { 0x10, 26 }, { 0x13, 27 }, { 0x1F, 28 },
	{ 0x14, 29 }, { 0x16, 30 }, { 0x2F, 31 }, { 0x11, 32 }, { 0x2D, 33 }, { 0x15, 34 }, { 0x2C, 35 },
	{ 0x34, 36 }, { 0x33, 37 }, { 0x92, 38 }, { 0x27, 39 }, { 0x0C, 40 }, { 0x1A, 41 }, { 0x1B, 42 },
	{ 0x35, 43 }, { 0x2B, 44 }, { 0x7D, 44 }, { 0x91, 45 }, { 0x2A, 46 }, { 0x36, 47 }, { 0x38, 48 },
	{ 0xB8, 49 }, { 0x1D, 50 }, { 0x9D, 51 }, { 0x0F, 52 }, { 0x39, 53 }, { 0x1C, 54 }, { 0x0E, 55 },
	{ 0xC7, 56 }, { 0xCF, 57 }, { 0xC9, 58 }, { 0xD1, 59 }, { 0xCB, 60 }, { 0xCD, 61 }, { 0xC8, 62 },
	{ 0xD0, 63 }, { 0x52, 64 }, { 0x4F, 65 }, { 0x50, 66 }, { 0x51, 67 }, { 0x4B, 68 }, { 0x4C, 69 },
	{ 0x4D, 70 }, { 0x47, 71 }, { 0x48, 72 }, { 0x49, 73 }, { 0x53, 74 }, { 0xB5, 75 }, { 0x37, 76 },
	{ 0x4A, 77 }, { 0x4E, 78 }, { 0x9C, 79 },
};

struct IconLayout
{
	bool custom;
	bool showPad;
	int keyCount;
	int cells[kMaxKeysPerIcon];
	int width;
};

struct PromptAnchors
{
	uint8_t* iconDrawFn = nullptr;
	uintptr_t spriteDrawFn = 0;
	int* widths = nullptr;
	const int* heights = nullptr;
	const int* cellU = nullptr;
	const int* cellV = nullptr;
	uintptr_t keyboardSheet = 0;
	const uint8_t* binds = nullptr;
	const uint8_t* keyState = nullptr;
};

PromptAnchors g_anchors;
void* g_iconOriginal = nullptr;
bool g_installed = false;
char g_status[160] = "not initialized";

int g_nativeWidths[Off::kIconCount] = {};
IconLayout g_layouts[Off::kIconCount] = {};
int g_appliedMode = -1;
uint8_t g_appliedBinds[Bind_Count] = {};

constexpr DWORD kPadPollMs = 16;
constexpr uint8_t kExtendedScanCode = 0x80;
constexpr uint8_t kScanCodeMask = 0x7F;
constexpr int kKeyNameScanShift = 16;
constexpr int kKeyNameExtendedBit = 24;
constexpr const char* kPadPreviousPage = "LB";
constexpr const char* kPadNextPage = "RB";

DWORD g_keyboardAt = 0;
std::atomic<DWORD> g_padAt{ 0 };
std::atomic<bool> g_padConnected{ false };

int Scaled(int value, int scale)
{
	return value * scale / Off::kFullScale;
}

int CellOf(uint8_t scanCode)
{
	for (const KeycapCell& keycap : kKeycapCells)
	{
		if (keycap.scanCode == scanCode)
			return keycap.cell;
	}

	return -1;
}

void DrawSprite(uintptr_t texture, int x, int y, int width, int height, int u, int v, int sourceWidth,
	int sourceHeight, uint32_t colour, int layer)
{
	const uintptr_t draw = g_anchors.spriteDrawFn;

	__asm
	{
		push 1
		push layer
		push 0
		push colour
		push sourceHeight
		push sourceWidth
		push v
		push u
		push height
		push width
		push y
		push x
		xor ecx, ecx
		mov edx, texture
		mov eax, draw
		call eax
		add esp, 0x30
	}
}

void DrawNativeIcon(int x, int y, int scaleX, int scaleY, int icon, uintptr_t texture, uint32_t colour, int layer)
{
	const uintptr_t original = reinterpret_cast<uintptr_t>(g_iconOriginal);

	__asm
	{
		push layer
		push colour
		push texture
		push icon
		push scaleY
		push scaleX
		mov ecx, x
		mov edx, y
		mov eax, original
		call eax
		add esp, 0x18
	}
}

int DrawPadPart(int left, int y, int scaleX, int scaleY, int icon, uintptr_t texture, uint32_t colour, int layer)
{
	const int width = Scaled(g_nativeWidths[icon], scaleX);
	const int height = Scaled(g_anchors.heights[icon], scaleY);

	// The native icon draw centres on the unscaled height; matching it keeps pad and keycap rows level with it.
	DrawSprite(texture, left, y - g_anchors.heights[icon] / 2, width, height, g_anchors.cellU[icon], g_anchors.cellV[icon],
		g_nativeWidths[icon], g_anchors.heights[icon], colour, layer);
	return width;
}

int DrawKeycap(int left, int y, int scaleX, int scaleY, int cell, uintptr_t sheet, uint32_t colour, int layer)
{
	const int width = Scaled(Off::kKeycapCell, scaleX);
	const int height = Scaled(Off::kKeycapCell, scaleY);
	const int u = (cell % Off::kKeycapColumns) * Off::kKeycapCell;
	const int v = (cell / Off::kKeycapColumns) * Off::kKeycapCell;

	DrawSprite(sheet, left, y - Off::kKeycapCell / 2, width, height, u, v, Off::kKeycapCell, Off::kKeycapCell, colour, layer);
	return width;
}

void __stdcall DrawIcon(int x, int y, int scaleX, int scaleY, int icon, uintptr_t texture, uint32_t colour,
	int layer)
{
	const bool custom = icon >= 0 && icon < Off::kIconCount && g_layouts[icon].custom;
	const uintptr_t sheet = custom ? *reinterpret_cast<const uintptr_t*>(g_anchors.keyboardSheet) : 0;

	if (sheet == 0)
	{
		DrawNativeIcon(x, y, scaleX, scaleY, icon, texture, colour, layer);
		return;
	}

	const IconLayout& layout = g_layouts[icon];
	int left = x - Scaled(layout.width, scaleX) / 2;

	if (layout.showPad)
		left += DrawPadPart(left, y, scaleX, scaleY, icon, texture, colour, layer);

	for (int i = 0; i < layout.keyCount; ++i)
		left += DrawKeycap(left, y, scaleX, scaleY, layout.cells[i], sheet, colour, layer);
}

__declspec(naked) void IconDrawDetour()
{
	__asm
	{
		push ebp
		mov ebp, esp
		push dword ptr [ebp + 0x1C]
		push dword ptr [ebp + 0x18]
		push dword ptr [ebp + 0x14]
		push dword ptr [ebp + 0x10]
		push dword ptr [ebp + 0x0C]
		push dword ptr [ebp + 0x08]
		push edx
		push ecx
		call DrawIcon
		pop ebp
		ret
	}
}

bool AnyBoundKeyDown(const uint8_t* binds)
{
	for (int bind = 0; bind < Bind_Count; ++bind)
	{
		if (binds[bind] != 0 && (g_anchors.keyState[binds[bind]] & Off::kKeyDown) != 0)
			return true;
	}

	return false;
}

// XInputGetState on an empty pad slot is slow (Microsoft advises against polling empty slots every frame).
void WatchPads()
{
	XInputPads::PressWatcher pads;

	for (;;)
	{
		if (pads.PollPressed())
			g_padAt.store(GetTickCount(), std::memory_order_relaxed);

		g_padConnected.store(pads.AnyConnected(), std::memory_order_relaxed);
		Sleep(kPadPollMs);
	}
}

int EffectiveMode(const uint8_t* binds)
{
	if (AnyBoundKeyDown(binds))
		g_keyboardAt = GetTickCount();

	const int chosen = g_settings.buttonPrompts;
	if (chosen > ButtonPrompts::Mode_Automatic && chosen < ButtonPrompts::Mode_Count)
		return chosen;

	const bool padLast = g_padAt.load(std::memory_order_relaxed) >= g_keyboardAt;
	return g_padConnected.load(std::memory_order_relaxed) && padLast ? ButtonPrompts::Mode_Controller
		: ButtonPrompts::Mode_Keyboard;
}

IconLayout LayoutFor(const IconKeys& keys, int mode, const uint8_t* binds)
{
	IconLayout layout = {};
	layout.width = g_nativeWidths[keys.icon];

	if (mode == ButtonPrompts::Mode_Controller)
		return layout;

	for (int i = 0; i < keys.count; ++i)
	{
		const int cell = CellOf(binds[keys.binds[i]]);
		if (cell >= 0)
			layout.cells[layout.keyCount++] = cell;
	}

	if (layout.keyCount == 0)
		return layout;

	layout.custom = true;
	layout.showPad = mode == ButtonPrompts::Mode_Both;
	layout.width = (layout.showPad ? g_nativeWidths[keys.icon] : 0) + layout.keyCount * Off::kKeycapCell;
	return layout;
}

void WriteWidths()
{
	DWORD protection = 0;
	const SIZE_T size = sizeof(int) * Off::kIconCount;

	if (!VirtualProtect(g_anchors.widths, size, PAGE_READWRITE, &protection))
		return;

	for (int icon = 0; icon < Off::kIconCount; ++icon)
		g_anchors.widths[icon] = g_layouts[icon].width;

	VirtualProtect(g_anchors.widths, size, protection, &protection);
}

void ApplyLayout(int mode, const uint8_t* binds)
{
	for (int icon = 0; icon < Off::kIconCount; ++icon)
	{
		g_layouts[icon] = {};
		g_layouts[icon].width = g_nativeWidths[icon];
	}

	for (const IconKeys& keys : kIconKeys)
		g_layouts[keys.icon] = LayoutFor(keys, mode, binds);

	WriteWidths();
	g_appliedMode = mode;
	std::memcpy(g_appliedBinds, binds, sizeof(g_appliedBinds));
}

bool InReadOnlyData(const void* table, size_t size)
{
	const ImageSection rdata = ImageScanner::ReadOnlyData();
	const auto begin = reinterpret_cast<uintptr_t>(rdata.begin);
	const auto address = reinterpret_cast<uintptr_t>(table);
	return rdata.begin != nullptr && address >= begin && address + size <= begin + rdata.size;
}

bool ResolveIconDraw()
{
	const ImageSection code = ImageScanner::Code();
	const size_t patternEnd = Off::kIconHeightAt + sizeof(Off::kLoadIconHeight) + sizeof(uint32_t);

	for (size_t i = 0; i + patternEnd <= code.size; ++i)
	{
		uint8_t* const site = code.begin + i;
		if (std::memcmp(site, Off::kLoadIconWidth, sizeof(Off::kLoadIconWidth)) != 0 ||
			std::memcmp(site + Off::kIconHeightAt, Off::kLoadIconHeight, sizeof(Off::kLoadIconHeight)) != 0)
		{
			continue;
		}

		uint8_t* const function = ImageScanner::FunctionStart(site);
		if (function == nullptr || g_anchors.iconDrawFn != nullptr)
			return false;

		g_anchors.iconDrawFn = function;
		g_anchors.widths = reinterpret_cast<int*>(ImageScanner::ReadDword(site + sizeof(Off::kLoadIconWidth)));
		g_anchors.heights = reinterpret_cast<const int*>(
			ImageScanner::ReadDword(site + Off::kIconHeightAt + sizeof(Off::kLoadIconHeight)));
	}

	if (g_anchors.iconDrawFn == nullptr)
		return false;

	const size_t length = ImageScanner::FunctionLength(g_anchors.iconDrawFn);
	uintptr_t pushed[3] = {};
	int pushes = 0;

	for (size_t i = 0; i + sizeof(Off::kPushIconCell) + sizeof(uint32_t) <= length && pushes < 3; ++i)
	{
		if (std::memcmp(g_anchors.iconDrawFn + i, Off::kPushIconCell, sizeof(Off::kPushIconCell)) == 0)
			pushed[pushes++] = ImageScanner::ReadDword(g_anchors.iconDrawFn + i + sizeof(Off::kPushIconCell));
	}

	const std::vector<uint8_t*> calls = ImageScanner::CallTargets(g_anchors.iconDrawFn);
	if (pushes != 3 || pushed[0] != reinterpret_cast<uintptr_t>(g_anchors.widths) || calls.size() != 1)
		return false;

	g_anchors.cellV = reinterpret_cast<const int*>(pushed[1]);
	g_anchors.cellU = reinterpret_cast<const int*>(pushed[2]);
	g_anchors.spriteDrawFn = reinterpret_cast<uintptr_t>(calls.front());
	return InReadOnlyData(g_anchors.widths, sizeof(int) * Off::kIconCount) &&
		InReadOnlyData(g_anchors.heights, sizeof(int) * Off::kIconCount) &&
		InReadOnlyData(g_anchors.cellU, sizeof(int) * Off::kIconCount) &&
		InReadOnlyData(g_anchors.cellV, sizeof(int) * Off::kIconCount);
}

bool ResolveKeyboardSheet()
{
	const size_t storeAt = 4 * (1 + sizeof(uint32_t));

	for (uint8_t* name : ImageScanner::FindString(Off::kKeyboardSheetAnchor))
	{
		for (uint8_t* site : ImageScanner::FindReferencesTo(name))
		{
			const uint8_t* const load = site - 1;
			if (load[0] != Off::kLoadEcxImm || load[5] != Off::kStoreEax || load[10] != Off::kCall ||
				load[15] != Off::kLoadEcxImm || load[storeAt] != Off::kStoreEax)
			{
				continue;
			}

			const uintptr_t global = ImageScanner::ReadDword(load + storeAt + 1);
			if (!ImageScanner::InData(global))
				continue;

			g_anchors.keyboardSheet = global;
			return true;
		}
	}

	return false;
}

bool ResolveMenuBinds()
{
	const std::vector<uint8_t*> hits = ImageScanner::FindBytes(ImageScanner::Code(), Off::kCopyFirstBind,
		sizeof(Off::kCopyFirstBind));
	const size_t secondAt = sizeof(Off::kCopyFirstBind) + sizeof(uint32_t);

	for (uint8_t* site : hits)
	{
		if (std::memcmp(site + secondAt, Off::kCopySecondBind, sizeof(Off::kCopySecondBind)) != 0)
			continue;

		const uintptr_t binds = ImageScanner::ReadDword(site + sizeof(Off::kCopyFirstBind));
		if (!ImageScanner::InData(binds))
			continue;

		for (size_t i = 0; i + sizeof(Off::kTestKeyState) + sizeof(uint32_t) <= Off::kKeyStateSearch; ++i)
		{
			if (std::memcmp(site + i, Off::kTestKeyState, sizeof(Off::kTestKeyState)) != 0)
				continue;

			const uintptr_t state = ImageScanner::ReadDword(site + i + sizeof(Off::kTestKeyState));
			if (!ImageScanner::InData(state))
				continue;

			g_anchors.binds = reinterpret_cast<const uint8_t*>(binds);
			g_anchors.keyState = reinterpret_cast<const uint8_t*>(state);
			return true;
		}
	}

	return false;
}

bool ReadBinds(uint8_t* out)
{
	return TryReadMemory(out, g_anchors.binds, Bind_Count);
}

}

bool ButtonPrompts::Install()
{
	if (g_installed)
		return true;

	if (!ImageScanner::Initialize() || !ResolveIconDraw() || !ResolveKeyboardSheet() || !ResolveMenuBinds())
	{
		sprintf_s(g_status, "button prompt anchors unavailable in this game version");
		LOG("ButtonPrompts: %s (icon=%p sheet=0x%X binds=%p)", g_status, g_anchors.iconDrawFn,
			static_cast<unsigned>(g_anchors.keyboardSheet), g_anchors.binds);
		return false;
	}

	std::memcpy(g_nativeWidths, g_anchors.widths, sizeof(g_nativeWidths));

	if (!HookManager::CreateAndEnableHook(g_anchors.iconDrawFn, reinterpret_cast<void*>(&IconDrawDetour),
		&g_iconOriginal, "ButtonPrompts::IconDraw"))
	{
		sprintf_s(g_status, "could not hook the prompt icon draw");
		return false;
	}

	Anchors::Record("Prompt icon draw", reinterpret_cast<uintptr_t>(g_anchors.iconDrawFn), "keyboard button prompts");
	Anchors::Record("Keyboard keycap sheet", g_anchors.keyboardSheet, "keyboard button prompts");
	Anchors::Record("Keyboard menu binds", reinterpret_cast<uintptr_t>(g_anchors.binds), "keyboard button prompts");

	std::thread(WatchPads).detach();

	g_installed = true;
	sprintf_s(g_status, "ready");
	LOG("ButtonPrompts: ready (icon=%p sprite=0x%X widths=%p sheet=0x%X binds=%p keys=%p)", g_anchors.iconDrawFn,
		static_cast<unsigned>(g_anchors.spriteDrawFn), static_cast<void*>(g_anchors.widths),
		static_cast<unsigned>(g_anchors.keyboardSheet), g_anchors.binds, g_anchors.keyState);
	return true;
}

bool KeyName(uint8_t scanCode, char* out, size_t capacity)
{
	if (scanCode == 0)
		return false;

	LONG lParam = static_cast<LONG>(scanCode & kScanCodeMask) << kKeyNameScanShift;
	if ((scanCode & kExtendedScanCode) != 0)
		lParam |= 1L << kKeyNameExtendedBit;

	return GetKeyNameTextA(lParam, out, static_cast<int>(capacity)) > 0;
}

void ButtonPrompts::PageKeyLabel(int direction, char* out, size_t capacity)
{
	if (out == nullptr || capacity == 0)
		return;

	const char* const pad = direction < 0 ? kPadPreviousPage : kPadNextPage;
	strncpy_s(out, capacity, pad, _TRUNCATE);

	if (g_appliedMode != Mode_Keyboard && g_appliedMode != Mode_Both)
		return;

	char key[32] = {};
	if (!KeyName(g_appliedBinds[direction < 0 ? Bind_Lb : Bind_Rb], key, sizeof(key)))
		return;

	if (g_appliedMode == Mode_Keyboard)
		strncpy_s(out, capacity, key, _TRUNCATE);
	else
		sprintf_s(out, capacity, "%s / %s", pad, key);
}

void ButtonPrompts::OnFrame()
{
	if (!g_installed)
		return;

	uint8_t binds[Bind_Count] = {};
	if (!ReadBinds(binds))
		return;

	const int mode = EffectiveMode(binds);
	if (mode == g_appliedMode && std::memcmp(binds, g_appliedBinds, sizeof(g_appliedBinds)) == 0)
		return;

	ApplyLayout(mode, binds);
}

const char* ButtonPrompts::StatusText()
{
	return g_status;
}
