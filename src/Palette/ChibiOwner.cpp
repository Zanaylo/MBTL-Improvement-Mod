#include "Palette/ChibiOwner.h"

ChibiOwner::Kind ChibiOwner::Of(int slot, int localSlot, uint64_t slotSteamId, uint64_t ownSteamId)
{
	if (slot == localSlot)
		return Kind::Ourselves;

	if (slotSteamId == 0)
		return Kind::Nobody;

	return slotSteamId == ownSteamId ? Kind::Ourselves : Kind::Member;
}
