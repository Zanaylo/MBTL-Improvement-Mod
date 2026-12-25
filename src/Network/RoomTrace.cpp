#include "Network/RoomTrace.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Network/FieldWatch.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"

#include <cstdint>

namespace {

namespace Room = GameOffsets::RoomWatch;

constexpr size_t kByte = 1;
constexpr size_t kWord = 2;
constexpr size_t kDword = 4;

struct GameField
{
	const char* name;
	uintptr_t rva;
	size_t bytes;
};

const GameField kFields[] = {
	{ "room task", Room::kRoomTaskState, kDword },
	{ "room question", Room::kRoomQuestion, kDword },
	{ "room menu state", Room::kRoomExtraMenu + Room::kRoomExtraMenuState, kDword },
	{ "room close reason", Room::kRoomCloseReason, kDword },
	{ "network close reason", Room::kNetworkCloseReason, kDword },
	{ "room owner", Room::kRoomOwner, kWord },
	{ "local member", Room::kRoomLocalMember, kWord },
	{ "room order 0", Room::kRoomOrder, kWord },
	{ "room order 1", Room::kRoomOrder + kWord, kWord },
	{ "seat 1 ready", Room::kRoomSeatReady, kByte },
	{ "seat 2 ready", Room::kRoomSeatReady + kByte, kByte },
	{ "network exit stage", Room::kNetworkExitStage, kDword },
	{ "network exit result", Room::kNetworkExitResult, kDword },
	{ "scene", Room::kSceneId, kDword },
	{ "match kind", Room::kMatchKind, kDword },
	{ "online match flag", Room::kOnlineMatchFlag, kByte },
	{ "local side", Room::kMatchLocalSide, kDword },
	{ "remote side", Room::kMatchRemoteSide, kDword },
};

constexpr int kGameFields = static_cast<int>(sizeof(kFields) / sizeof(kFields[0]));
constexpr int kBackendField = kGameFields;
constexpr int kSpectatorsField = kGameFields + 1;
constexpr int kMemberSlotFields = kGameFields + 2;
constexpr int kMemberBarrierFields = kMemberSlotFields + Room::kRoomMembers;
constexpr int kMemberTakesPartFields = kMemberBarrierFields + Room::kRoomMembers;
constexpr int kAllFields = kMemberTakesPartFields + Room::kRoomMembers;

FieldWatch g_watch(kAllFields);
bool g_tracing = false;

int64_t ReadSigned(uintptr_t rva, size_t bytes)
{
	int32_t dword = 0;
	int16_t word = 0;
	int8_t byte = 0;
	const void* const at = reinterpret_cast<const void*>(GetGameBaseAddress() + rva);

	if (bytes == kByte)
		return TryReadMemory(&byte, at, sizeof(byte)) ? byte : 0;

	if (bytes == kWord)
		return TryReadMemory(&word, at, sizeof(word)) ? word : 0;

	return TryReadMemory(&dword, at, sizeof(dword)) ? dword : 0;
}

void Observe(int index, const char* name, int64_t value)
{
	if (!g_watch.Update(index, value))
		return;

	NetLog::Write("room trace: %s %lld -> %lld", name, static_cast<long long>(g_watch.Previous(index)),
		static_cast<long long>(value));
}

void ObserveMember(int index, int member, const char* what, int64_t value)
{
	if (!g_watch.Update(index, value))
		return;

	NetLog::Write("room trace: member %d %s %lld -> %lld", member, what,
		static_cast<long long>(g_watch.Previous(index)), static_cast<long long>(value));
}

void ObserveMembers()
{
	for (int member = 0; member < Room::kRoomMembers; ++member)
	{
		const uintptr_t offset = static_cast<uintptr_t>(member) * Room::kRoomMemberStride;

		ObserveMember(kMemberSlotFields + member, member, "slot", ReadSigned(Room::kRoomMemberSlotBase + offset, kDword));
		ObserveMember(kMemberBarrierFields + member, member, "barrier",
			ReadSigned(Room::kRoomMemberBarrierBase + offset, kDword));
		ObserveMember(kMemberTakesPartFields + member, member, "takes part",
			ReadSigned(Room::kRoomMemberTakesPartBase + offset, kByte));
	}
}

bool ShouldTrace(const NetLink::Snapshot& link)
{
	return NetLog::IsEnabled() && (link.lobby != 0 || link.backend != NetLink::Backend_None);
}

void Follow(bool tracing)
{
	if (tracing == g_tracing)
		return;

	g_tracing = tracing;
	g_watch.Reset();
	NetLog::Write("room trace %s", tracing ? "started" : "stopped");
}

}

void RoomTrace::Update()
{
	const NetLink::Snapshot& link = NetLink::Current();

	Follow(ShouldTrace(link));

	if (!g_tracing)
		return;

	for (int i = 0; i < kGameFields; ++i)
		Observe(i, kFields[i].name, ReadSigned(kFields[i].rva, kFields[i].bytes));

	Observe(kBackendField, "ggpo backend", link.backend);
	Observe(kSpectatorsField, "ggpo spectators", link.spectators);
	ObserveMembers();
}
