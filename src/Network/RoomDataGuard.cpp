#include "Network/RoomDataGuard.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Network/NetLog.h"
#include "Network/RoomDataThunk.h"
#include "Network/SteamInterfaces.h"

#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

namespace Room = GameOffsets::RoomData;

using InviteFn = void(__thiscall*)(void* self, void* request);

InviteFn g_inviteOriginal = nullptr;
volatile LONG g_blocked = 0;
long g_reported = 0;

uint64_t LobbyAt(const void* holder)
{
	uint64_t lobby = 0;
	return TryReadMemory(&lobby, holder, sizeof(lobby)) ? lobby : 0;
}

size_t LengthOf(const char* value)
{
	return value == nullptr ? 0 : std::strlen(value);
}

// The parse runs whether or not a match is live, so we read the same keys the game is about to read and only drop a
// room whose blobs cannot fit; a reachable but unreadable lobby falls through untouched.
bool IsMaliciousLobby(uint64_t lobby)
{
	if (lobby == 0 || !SteamInterfaces::IsReady())
		return false;

	const char* const size = SteamInterfaces::GetLobbyData(lobby, Room::kKeyRoomDataSize);
	const char* const data = SteamInterfaces::GetLobbyData(lobby, Room::kKeyRoomData);
	const char* const other = SteamInterfaces::GetLobbyData(lobby, Room::kKeyRoomDataOther);

	const long declared = size == nullptr ? 0 : std::atol(size);

	return !RoomDataGuard::IsBlobSafe(declared, LengthOf(data), LengthOf(other));
}

void Drop()
{
	InterlockedIncrement(&g_blocked);
}

bool __cdecl ShouldDrop(const void* lobbyHolder)
{
	if (lobbyHolder == nullptr || !IsMaliciousLobby(LobbyAt(lobbyHolder)))
		return false;

	Drop();
	return true;
}

void __fastcall HookedInvite(void* self, void*, void* request)
{
	if (!ShouldDrop(request))
		g_inviteOriginal(self, request);
}

bool PrologueMatches(uintptr_t address, const uint8_t* expected, size_t length)
{
	uint8_t actual[16] = {};

	return length <= sizeof(actual) && IsInGameModule(address) &&
		TryReadMemory(actual, reinterpret_cast<const void*>(address), length) &&
		std::memcmp(actual, expected, length) == 0;
}

}

bool RoomDataGuard::Install()
{
	const uintptr_t base = GetGameBaseAddress();
	const uintptr_t parse = base + Room::kFnRoomDataExternal;
	const uintptr_t invite = base + Room::kFnRoomDataExternalInvite;

	if (base == 0 || !PrologueMatches(parse, Room::kParsePrologue, sizeof(Room::kParsePrologue)) ||
		!PrologueMatches(invite, Room::kInvitePrologue, sizeof(Room::kInvitePrologue)))
	{
		LOG("RoomDataGuard: room data readers are not where this build expects them, left alone");
		return false;
	}

	RoomDataThunk::Bind(&ShouldDrop);

	const bool parsed = HookManager::CreateAndEnableHook(reinterpret_cast<void*>(parse),
		RoomDataThunk::Entry(), RoomDataThunk::OriginalSlot(), "RoomDataParse");
	const bool invited = HookManager::CreateAndEnableHook(reinterpret_cast<void*>(invite),
		reinterpret_cast<void*>(&HookedInvite), reinterpret_cast<void**>(&g_inviteOriginal), "RoomDataInvite");

	LOG("RoomDataGuard: over-long room data blobs are dropped: %s", parsed && invited ? "yes" : "NO");
	return parsed && invited;
}

void RoomDataGuard::OnFrame()
{
	const long blocked = Blocked();

	if (blocked == g_reported)
		return;

	g_reported = blocked;
	NetLog::Write("room data guard: dropped so far %ld room(s) with over-long data", blocked);
}

long RoomDataGuard::Blocked()
{
	return g_blocked;
}
