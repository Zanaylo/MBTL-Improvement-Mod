#include "Game/Menus/ChibiHolder.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"

namespace {

namespace Off = GameOffsets::ChibiHolder;

ChibiHolder::Avatar ReadAvatar(uintptr_t address)
{
	ChibiHolder::Avatar avatar = {};
	uint8_t active = 0;

	if (!TryRead(address, active) || active == 0 || !TryRead(address + Off::kAvatarChara, avatar.chara) ||
		!TryRead(address + Off::kAvatarColour, avatar.colour))
	{
		return avatar;
	}

	avatar.paletteSlot = address + Off::kAvatarPalette;
	avatar.active = true;
	return avatar;
}

}

bool ChibiHolder::Read(uintptr_t address, Holder& out)
{
	out = {};

	if (address == 0 || !TryRead(address + Off::kPicked, out.picked))
		return false;

	for (int i = 0; i < kAvatars; ++i)
		out.avatars[i] = ReadAvatar(address + Off::kAvatars + i * Off::kAvatarStride);

	return true;
}
