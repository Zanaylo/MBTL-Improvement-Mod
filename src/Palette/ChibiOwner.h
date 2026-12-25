#pragma once

#include <cstdint>

namespace ChibiOwner
{
	enum class Kind
	{
		Nobody,
		Ourselves,
		Member
	};

	Kind Of(int slot, int localSlot, uint64_t slotSteamId, uint64_t ownSteamId);
}
