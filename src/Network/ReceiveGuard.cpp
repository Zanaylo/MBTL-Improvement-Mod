#include "Network/ReceiveGuard.h"

#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Hooks/CodePatch.h"
#include "Network/GgpoInputPacket.h"
#include "Network/NetLog.h"
#include "Network/NetcodeMap.h"

#include <windows.h>

#include <cstdint>
#include <cstring>

namespace {

namespace Code = GameOffsets::NetcodeSites;

constexpr uint8_t kCallRel32 = 0xE8;
constexpr size_t kCallBytes = 5;

volatile LONG g_dropped = 0;
volatile LONG g_lastDroppedBytes = 0;
volatile LONG g_malformed = 0;
long g_reported = 0;

bool Fits(size_t size, size_t capacity)
{
	if (size <= capacity)
		return true;

	InterlockedExchange(&g_lastDroppedBytes, static_cast<LONG>(size));
	InterlockedIncrement(&g_dropped);
	return false;
}

// GGPO unpacks an input packet by the bit count inside it: 65535 bits write 8191 bytes over a 4096-byte stack buffer.
bool IsSafeToUnpack(const uint8_t* packet, size_t size)
{
	if (size <= Code::kGgpoPacketTypeAt || packet[Code::kGgpoPacketTypeAt] != Code::kGgpoInputPacket ||
		GgpoInputPacket::IsWellFormed(packet, size))
	{
		return true;
	}

	InterlockedIncrement(&g_malformed);
	return false;
}

bool Redirect(uint8_t* call, void* target)
{
	if (call == nullptr || *call != kCallRel32)
		return false;

	const auto relative = static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) -
		(reinterpret_cast<uintptr_t>(call) + kCallBytes));

	return CodePatch::Write(call + 1, &relative, sizeof(relative));
}

}

// Both receivers copy a Steam message into a fixed stack buffer with the sender's own length. The buffer was zeroed just
// before, so a dropped message reads as type 0, which the game ignores.
void* __cdecl ReceiveGuard::CopyGgpoPacket(void* buffer, const void* data, size_t size)
{
	if (!Fits(size, Code::kGgpoPacketBytes) || !IsSafeToUnpack(static_cast<const uint8_t*>(data), size))
		return buffer;

	return std::memcpy(buffer, data, size);
}

void* __cdecl ReceiveGuard::CopyMatchMessage(void* buffer, const void* data, size_t size)
{
	if (Fits(size, Code::kProfilePacketBytes))
		return std::memcpy(buffer, data, size);

	constexpr uint32_t kEmpty = 0;
	std::memcpy(static_cast<uint8_t*>(buffer) + Code::kProfilePacketBytes, &kEmpty, sizeof(kEmpty));
	return buffer;
}

bool ReceiveGuard::Install()
{
	const ReceiveSites& sites = NetcodeMap::Addresses().receive;
	const bool ggpo = Redirect(sites.ggpoCopy, &CopyGgpoPacket);
	const bool match = Redirect(sites.matchCopy, &CopyMatchMessage);

	LOG("ReceiveGuard: unsafe packets are dropped in GGPO %s, in match messages %s", ggpo ? "yes" : "NO",
		match ? "yes" : "NO");
	return ggpo && match;
}

void ReceiveGuard::OnFrame()
{
	const long dropped = Dropped();

	if (dropped == g_reported)
		return;

	g_reported = dropped;
	NetLog::Write("receive guard: dropped so far %ld oversized packet(s), the last of %ld bytes, and %ld malformed input "
		"packet(s)", g_dropped, g_lastDroppedBytes, g_malformed);
}

long ReceiveGuard::Dropped()
{
	return g_dropped + g_malformed;
}
