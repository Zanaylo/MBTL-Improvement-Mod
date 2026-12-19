#include "Game/GameDraw.h"

#include "Core/utils.h"

#include <cstring>

namespace {

// Verified on MBTL.exe PE stamp 0x6B0E6993; prologue checks keep future game patches from calling wrong code.
constexpr uintptr_t kFontTableRva = 0x6EA298;
constexpr uintptr_t kFontIndexRva = 0x6EA498;
constexpr uint32_t kFontCount = 128;
constexpr uintptr_t kFontLoadedOffset = 0x04;
constexpr uintptr_t kFontScaleXOffset = 0x20124;
constexpr uintptr_t kFontScaleYOffset = 0x20128;

constexpr uintptr_t kFnTextRightRva = 0x0AE0F0;
constexpr uintptr_t kFnTextCentreRva = 0x0AE130;
constexpr uintptr_t kFnTextLeftRva = 0x0AE170;

constexpr uint8_t kAlignPrologue[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0x57, 0xFF, 0x75, 0x14, 0x8B, 0xF9 };
constexpr uint8_t kLeftPrologue[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0x9C, 0x00, 0x00, 0x00, 0xA1 };

using TextFn = void(__fastcall*)(void* font, void* unused, int flag, int x, int y, const char* text,
	uint32_t colour, uint32_t shadowColour, int layer);

uintptr_t ResolveChecked(uintptr_t rva, const uint8_t* prologue, size_t prologueSize)
{
	const uintptr_t base = GetGameBaseAddress();
	if (base == 0)
		return 0;

	const uintptr_t address = base + rva;
	if (!IsInGameModule(address))
		return 0;

	uint8_t bytes[16] = {};
	if (prologueSize > sizeof(bytes) || !TryReadMemory(bytes, reinterpret_cast<const void*>(address), prologueSize))
		return 0;

	return std::memcmp(bytes, prologue, prologueSize) == 0 ? address : 0;
}

uintptr_t TextFunction(GameDraw::Align align)
{
	static uintptr_t right = ResolveChecked(kFnTextRightRva, kAlignPrologue, sizeof(kAlignPrologue));
	static uintptr_t centre = ResolveChecked(kFnTextCentreRva, kAlignPrologue, sizeof(kAlignPrologue));
	static uintptr_t left = ResolveChecked(kFnTextLeftRva, kLeftPrologue, sizeof(kLeftPrologue));

	switch (align)
	{
	case GameDraw::Align_Centre:
		return centre;
	case GameDraw::Align_Right:
		return right;
	default:
		return left;
	}
}

uint8_t* ResolveFont(int requested)
{
	const uintptr_t base = GetGameBaseAddress();
	if (base == 0)
		return nullptr;

	uint32_t index = static_cast<uint32_t>(requested);
	if (requested == GameDraw::kCurrentFont && !TryRead(base + kFontIndexRva, index))
		return nullptr;

	if (index >= kFontCount)
		return nullptr;

	uint32_t fontAddress = 0;
	if (!TryRead(base + kFontTableRva + static_cast<uintptr_t>(index) * sizeof(uint32_t), fontAddress) ||
		fontAddress == 0)
	{
		return nullptr;
	}

	uint8_t loaded = 0;
	if (!TryRead(static_cast<uintptr_t>(fontAddress) + kFontLoadedOffset, loaded) || loaded == 0)
		return nullptr;

	return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(fontAddress));
}

int& Field(uint8_t* font, uintptr_t offset)
{
	return *reinterpret_cast<int*>(font + offset);
}

}

bool GameDraw::Text(Align align, int x, int y, const char* text, uint32_t colour, int layer, Style style)
{
	if (text == nullptr || style.scale <= 0)
		return false;

	const uintptr_t draw = TextFunction(align);
	uint8_t* const font = ResolveFont(style.font);
	if (draw == 0 || font == nullptr)
		return false;

	const int prevScaleX = Field(font, kFontScaleXOffset);
	const int prevScaleY = Field(font, kFontScaleYOffset);

	Field(font, kFontScaleXOffset) = style.scale;
	Field(font, kFontScaleYOffset) = style.scale;

	reinterpret_cast<TextFn>(draw)(font, nullptr, 0, x, y, text, colour, 0, layer);

	Field(font, kFontScaleXOffset) = prevScaleX;
	Field(font, kFontScaleYOffset) = prevScaleY;
	return true;
}
