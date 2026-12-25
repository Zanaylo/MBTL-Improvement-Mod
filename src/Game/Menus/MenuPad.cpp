#include "Game/Menus/MenuPad.h"

#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <cstring>

namespace {

namespace Off = GameOffsets::MenuPad;

using AsksFn = int(__fastcall*)(void* pad, void* unused, int repeat);

uintptr_t g_fetchFn = 0;
AsksFn g_confirmFn = nullptr;
AsksFn g_cancelFn = nullptr;

template <size_t Size>
uint8_t* CallAfter(const uint8_t* code, size_t length, const uint8_t (&pattern)[Size])
{
	for (size_t i = 0; i + Size + sizeof(uint32_t) <= length; ++i)
	{
		if (std::memcmp(code + i, pattern, Size) == 0)
			return ImageScanner::CallTargetOf(const_cast<uint8_t*>(code) + i + Size - 1);
	}

	return nullptr;
}

bool Pressed(const uint8_t* pad, int button)
{
	return (pad[Off::kButtons + button] & Off::kTriggered) != 0;
}

void Fetch(int player, uint8_t* pad)
{
	const uintptr_t fetch = g_fetchFn;

	__asm
	{
		mov ecx, pad
		mov edx, player
		push 0
		mov eax, fetch
		call eax
		add esp, 4
	}
}

}

bool MenuPad::Resolve(const uint8_t* updateInputFn, size_t length)
{
	g_fetchFn = reinterpret_cast<uintptr_t>(CallAfter(updateInputFn, length, Off::kFetchCall));
	g_confirmFn = reinterpret_cast<AsksFn>(CallAfter(updateInputFn, length, Off::kConfirmCall));
	g_cancelFn = reinterpret_cast<AsksFn>(CallAfter(updateInputFn, length, Off::kCancelCall));
	return g_fetchFn != 0 && g_confirmFn != nullptr && g_cancelFn != nullptr;
}

bool MenuPad::Read(int player, State& out)
{
	out = State{};

	if (g_fetchFn == 0 || g_confirmFn == nullptr || g_cancelFn == nullptr)
		return false;

	uint8_t pad[Off::kSize] = {};
	Fetch(player, pad);

	const uint8_t lever = pad[Off::kDirection];
	out.vertical = (lever == Off::kLeverDown) - (lever == Off::kLeverUp);
	out.horizontal = (lever == Off::kLeverRight) - (lever == Off::kLeverLeft);
	out.confirm = g_confirmFn(pad, nullptr, 1) != 0;
	out.cancel = g_cancelFn(pad, nullptr, 1) != 0;
	out.openMenu = Pressed(pad, Off::kButtonOpenMenu);
	out.delay = Pressed(pad, Off::kButtonDelay);
	return true;
}
