#pragma once

namespace RoomDataThunk
{
	using ShouldDropFn = bool(__cdecl*)(const void* lobbyHolder);

	void Bind(ShouldDropFn shouldDrop);
	void** OriginalSlot();
	void* Entry();
}
