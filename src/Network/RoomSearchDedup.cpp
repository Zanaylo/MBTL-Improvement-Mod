#include "Network/RoomSearchDedup.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Network/HostPalettes.h"
#include "Network/NetLog.h"
#include "Network/SteamInterfaces.h"

#include <Windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

using OnLobbyMatchListFn = void(__fastcall*)(void*, void*, void*, uint32_t);

constexpr uintptr_t kResultStateOffset = 0x00;
constexpr uintptr_t kResultErrorOffset = 0x04;
constexpr uintptr_t kResultCountAOffset = 0x10;
constexpr uintptr_t kResultCountBOffset = 0x14;
constexpr uintptr_t kResultListOffset = 0x18;
constexpr size_t kResultEntryStride = 0xA50;
constexpr uintptr_t kEntryLobbyIdOffset = 0x08;
constexpr uintptr_t kEntryMemberCountOffset = 0x14;
constexpr uintptr_t kNodeNextOffset = 0x40;
constexpr uint32_t kStateDone = 2;
constexpr int kMaxResults = 20;
constexpr const char* kOwnerDataKey = "MD09";

OnLobbyMatchListFn g_original = nullptr;
void* g_target = nullptr;
volatile LONG g_removedCount = 0;

bool MatchesPrologue(uintptr_t addr)
{
	static constexpr uint8_t kExpected[] = {
		0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0xF4, 0x0C, 0x00, 0x00
	};
	uint8_t actual[sizeof(kExpected)] = {};

	return TryReadMemory(actual, reinterpret_cast<const void*>(addr), sizeof(actual)) &&
		memcmp(actual, kExpected, sizeof(kExpected)) == 0;
}

bool BetterCandidate(const RoomSearchDedup::Entry& candidate, const RoomSearchDedup::Entry& current)
{
	if (candidate.memberCount != current.memberCount)
		return candidate.memberCount > current.memberCount;

	return candidate.lobbyId > current.lobbyId;
}

uint64_t ResolveOwner(uint64_t lobbyId)
{
	const uint64_t owner = SteamInterfaces::GetLobbyOwner(lobbyId);

	if (owner != 0)
		return owner;

	const char* const text = SteamInterfaces::GetLobbyData(lobbyId, kOwnerDataKey);
	return (text != nullptr && text[0] != '\0') ? strtoull(text, nullptr, 10) : 0;
}

void CompactLinkedList(const bool* keep, int total, uint32_t keptCount)
{
	const uintptr_t gameBase = GetGameBaseAddress();
	uintptr_t head = 0;
	if (!TryReadMemory(&head, reinterpret_cast<const void*>(gameBase + GameOffsets::RoomWatch::kSearchNodeListHead),
		sizeof(head)) || head == 0)
	{
		return;
	}

	uintptr_t nodes[kMaxResults] = {};
	uintptr_t cursor = head;
	for (int i = 0; i < total; ++i)
	{
		if (cursor == 0)
			return;

		nodes[i] = cursor;
		if (!TryReadMemory(&cursor, reinterpret_cast<const void*>(cursor + kNodeNextOffset), sizeof(cursor)))
			return;
	}

	uintptr_t newHead = 0;
	uintptr_t tail = 0;
	for (int i = 0; i < total; ++i)
	{
		if (!keep[i])
			continue;

		if (newHead == 0)
			newHead = nodes[i];
		else
			TryWriteMemory(reinterpret_cast<void*>(tail + kNodeNextOffset), &nodes[i], sizeof(nodes[i]));

		tail = nodes[i];
	}

	if (tail != 0)
	{
		const uintptr_t nullNext = 0;
		TryWriteMemory(reinterpret_cast<void*>(tail + kNodeNextOffset), &nullNext, sizeof(nullNext));
	}

	TryWriteMemory(reinterpret_cast<void*>(gameBase + GameOffsets::RoomWatch::kSearchNodeListHead),
		&newHead, sizeof(newHead));
	TryWriteMemory(reinterpret_cast<void*>(gameBase + GameOffsets::RoomWatch::kSearchLobbyCountA),
		&keptCount, sizeof(keptCount));
	TryWriteMemory(reinterpret_cast<void*>(gameBase + GameOffsets::RoomWatch::kSearchLobbyCountB),
		&keptCount, sizeof(keptCount));
}

void DeduplicateResults(void* self)
{
	if (self == nullptr || !SteamInterfaces::IsReady())
		return;

	auto* const base = reinterpret_cast<uint8_t*>(self);
	uint32_t state = 0;
	uint32_t err = 1;
	uint32_t count = 0;

	if (!TryReadMemory(&state, base + kResultStateOffset, sizeof(state)) || state != kStateDone ||
		!TryReadMemory(&err, base + kResultErrorOffset, sizeof(err)) || err != 0 ||
		!TryReadMemory(&count, base + kResultCountBOffset, sizeof(count)) ||
		count <= 1 || count > static_cast<uint32_t>(kMaxResults))
	{
		return;
	}

	const int total = static_cast<int>(count);
	RoomSearchDedup::Entry entries[kMaxResults] = {};

	for (int i = 0; i < total; ++i)
	{
		const uint8_t* const row = base + kResultListOffset + static_cast<size_t>(i) * kResultEntryStride;
		uint64_t lobbyId = 0;
		uint16_t members = 0;

		if (!TryReadMemory(&lobbyId, row + kEntryLobbyIdOffset, sizeof(lobbyId)) ||
			!TryReadMemory(&members, row + kEntryMemberCountOffset, sizeof(members)))
		{
			return;
		}

		entries[i].lobbyId = lobbyId;
		entries[i].ownerSteamId = lobbyId != 0 ? ResolveOwner(lobbyId) : 0;
		entries[i].memberCount = static_cast<int>(members);
	}

	bool keep[kMaxResults] = {};
	const int kept = RoomSearchDedup::SelectUnique(entries, total, keep);

	if (kept >= total)
		return;

	int writeIdx = 0;
	for (int i = 0; i < total; ++i)
	{
		if (!keep[i])
			continue;

		if (writeIdx != i)
		{
			memmove(base + kResultListOffset + static_cast<size_t>(writeIdx) * kResultEntryStride,
				base + kResultListOffset + static_cast<size_t>(i) * kResultEntryStride,
				kResultEntryStride);
		}
		++writeIdx;
	}

	const uint32_t newCount = static_cast<uint32_t>(writeIdx);
	TryWriteMemory(base + kResultCountAOffset, &newCount, sizeof(newCount));
	TryWriteMemory(base + kResultCountBOffset, &newCount, sizeof(newCount));
	CompactLinkedList(keep, total, newCount);

	const int removed = total - writeIdx;
	InterlockedExchangeAdd(&g_removedCount, removed);
	NetLog::Write("room search dedup: removed %d duplicate room(s), %d remaining", removed, writeIdx);
}

void CollectHostPalettes(const void* self)
{
	const auto* const base = static_cast<const uint8_t*>(self);
	uint32_t state = 0;
	uint32_t count = 0;

	if (self == nullptr || !SteamInterfaces::IsReady() ||
		!TryReadMemory(&state, base + kResultStateOffset, sizeof(state)) || state != kStateDone ||
		!TryReadMemory(&count, base + kResultCountBOffset, sizeof(count)) || count > static_cast<uint32_t>(kMaxResults))
	{
		return;
	}

	uint64_t lobbies[kMaxResults] = {};

	for (uint32_t i = 0; i < count; ++i)
		TryReadMemory(&lobbies[i], base + kResultListOffset + i * kResultEntryStride + kEntryLobbyIdOffset, sizeof(lobbies[i]));

	HostPalettes::Collect(lobbies, static_cast<int>(count));
}

void __fastcall HookedOnLobbyMatchList(void* self, void* edx, void* matchList, uint32_t ioFailure)
{
	if (g_original != nullptr)
		g_original(self, edx, matchList, ioFailure);

	if (ioFailure != 0)
		return;

	DeduplicateResults(self);
	CollectHostPalettes(self);
}

}

int RoomSearchDedup::SelectUnique(const Entry* entries, int count, bool* outKeep)
{
	if (entries == nullptr || outKeep == nullptr || count <= 0)
		return 0;

	for (int i = 0; i < count; ++i)
		outKeep[i] = true;

	for (int i = 0; i < count; ++i)
	{
		if (!outKeep[i])
			continue;

		for (int j = i + 1; j < count; ++j)
		{
			if (!outKeep[j])
				continue;

			const bool sameLobby = entries[i].lobbyId != 0 && entries[i].lobbyId == entries[j].lobbyId;
			const bool sameOwner = entries[i].ownerSteamId != 0 &&
				entries[i].ownerSteamId == entries[j].ownerSteamId;

			if (!sameLobby && !sameOwner)
				continue;

			if (BetterCandidate(entries[j], entries[i]))
			{
				outKeep[i] = false;
				break;
			}

			outKeep[j] = false;
		}
	}

	int kept = 0;
	for (int i = 0; i < count; ++i)
	{
		if (outKeep[i])
			++kept;
	}

	return kept;
}

bool RoomSearchDedup::Install()
{
	if (g_target != nullptr)
		return true;

	const uintptr_t addr = GetGameBaseAddress() + GameOffsets::RoomWatch::kFnLobbyMatchList;
	if (!IsInGameModule(addr) || !MatchesPrologue(addr))
	{
		LOG("RoomSearchDedup: lobby search handler is not where this game version expects it");
		return false;
	}

	if (!HookManager::CreateAndEnableHook(reinterpret_cast<void*>(addr),
		reinterpret_cast<void*>(&HookedOnLobbyMatchList),
		reinterpret_cast<void**>(&g_original), "RoomSearchDedup"))
	{
		LOG("RoomSearchDedup: failed to hook lobby search handler");
		return false;
	}

	g_target = reinterpret_cast<void*>(addr);
	LOG("RoomSearchDedup: installed");
	return true;
}

int RoomSearchDedup::GetRemovedCount()
{
	return static_cast<int>(InterlockedCompareExchange(&g_removedCount, 0, 0));
}
