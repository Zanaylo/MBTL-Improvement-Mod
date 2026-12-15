#include "Replay/ReplayPad.h"

#include "Replay/ReplayControlMap.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayMemory.h"

#include <cstring>

namespace {

namespace Controls = GameOffsets::ReplayControls;
namespace Replay = GameOffsets::Replay;

struct Pad
{
	void* owner;
	uint8_t lever;
	uint8_t leverPressed;
	uint8_t rest[2];
	uint8_t buttons[Replay::kPadButtonCount];
	uint8_t tail[0x14];
};

static_assert(sizeof(Pad) == 0x3C, "the pad reader writes this much");

using ReadPad_t = void(__fastcall*)(Pad*, void*);
using ButtonMask_t = uint32_t(__fastcall*)(void*, void*);

uint32_t MaskOf(void* owner, size_t method)
{
	if (owner == nullptr)
		return 0;

	return reinterpret_cast<ButtonMask_t>((*static_cast<void***>(owner))[method])(owner, nullptr);
}

bool Any(const Pad& pad, uint32_t mask, uint8_t state)
{
	for (int i = 0; i < Replay::kPadButtonCount; ++i)
	{
		if ((mask >> i & 1) != 0 && (pad.buttons[i] & state) != 0)
			return true;
	}

	return false;
}

uint8_t* ButtonsOf(int pad)
{
	return &GameValue<uint8_t>(ReplayMap::Addresses().padButtons + pad * Replay::kPadStride);
}

}

ReplayButtons ReplayPad::Read()
{
	const ReplayControlAddresses& at = ReplayControlMap::Addresses();
	Pad pad = {};
	reinterpret_cast<ReadPad_t>(at.readPad)(&pad, nullptr);

	const bool swapped = GameValue<int>(at.swapConfirm) != 0;
	const uint32_t confirm = MaskOf(pad.owner, swapped ? Controls::kCancelMaskMethod : Controls::kConfirmMaskMethod);
	const uint32_t cancel = MaskOf(pad.owner, swapped ? Controls::kConfirmMaskMethod : Controls::kCancelMaskMethod);
	const auto pressed = [&pad](int button) { return (pad.buttons[button] & Controls::kPressed) != 0; };

	ReplayButtons buttons;
	buttons.lever = pad.leverPressed;
	buttons.confirm = Any(pad, confirm, Controls::kPressed);
	buttons.cancel = Any(pad, cancel, Controls::kPressed);
	buttons.cancelDown = Any(pad, cancel, Controls::kDown);
	buttons.slow = pressed(Controls::kButtonL1);
	buttons.fast = pressed(Controls::kButtonR1);
	buttons.previousRound = pressed(Controls::kButtonL2);
	buttons.nextRound = pressed(Controls::kButtonR2);
	return buttons;
}

ReplayPad::SilencedScope::SilencedScope()
{
	for (int pad = 0; pad < Replay::kPadCount; ++pad)
	{
		std::memcpy(m_saved[pad], ButtonsOf(pad), Replay::kPadButtonCount);
		std::memset(ButtonsOf(pad), 0, Replay::kPadButtonCount);
	}
}

ReplayPad::SilencedScope::~SilencedScope()
{
	for (int pad = 0; pad < Replay::kPadCount; ++pad)
		std::memcpy(ButtonsOf(pad), m_saved[pad], Replay::kPadButtonCount);
}
