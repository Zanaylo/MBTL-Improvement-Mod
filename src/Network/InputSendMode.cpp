#include "Network/InputSendMode.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Hooks/CodePatch.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/NetcodeMap.h"

#include <windows.h>

#include <cstring>

namespace {

namespace Code = GameOffsets::NetcodeSites;

struct SteamIdentity
{
	int32_t type;
	int32_t size;
	uint64_t steamId;
};

constexpr uint8_t kCallRel32 = 0xE8;
constexpr size_t kCallBytes = 5;

enum : int
{
	kIdentityBelowFrame = static_cast<int>(Code::kPacketSendIdentityBelowFrame),
	kChannel = Code::kGgpoChannel
};

long g_sentWithoutWaiting = 0;
long g_reported = 0;
bool g_installed = false;

bool IsOpponent(uint64_t steamId)
{
	const NetLink::Snapshot& link = NetLink::Current();
	return link.hasPeer && link.peer.id == steamId;
}

int __cdecl ChooseFlags(const uint8_t* packet, const SteamIdentity* target)
{
	const int flags = InputSendMode::FlagsFor(packet[Code::kGgpoPacketTypeAt], IsOpponent(target->steamId),
		g_settings.unreliableInputs);

	if (flags == Code::kSendUnreliableNoNagle)
		++g_sentWithoutWaiting;

	return flags;
}

// Stands in for push 1 / push 9 / push esi. The game still needs ecx (Steam interface) and edx (packet) afterwards.
__declspec(naked) void PushSendArguments()
{
	__asm
	{
		push ecx
		push edx
		lea eax, [ebp - kIdentityBelowFrame]
		push eax
		push edx
		call ChooseFlags
		add esp, 8
		pop edx
		pop ecx
		xchg eax, [esp]
		push dword ptr [esp]
		mov dword ptr [esp + 4], kChannel
		push esi
		jmp eax
	}
}

bool RedirectToStub(uint8_t* site)
{
	uint8_t call[kCallBytes] = { kCallRel32 };
	const auto relative = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&PushSendArguments) -
		(reinterpret_cast<uintptr_t>(site) + kCallBytes));

	std::memcpy(call + 1, &relative, sizeof(relative));
	return CodePatch::Write(site, call, kCallBytes);
}

}

// The game sends GGPO as reliable, so one lost packet holds back every later input for a round trip. Each input packet
// already repeats all the unconfirmed inputs. The sync handshake does not, and retries only after 2 s.
int InputSendMode::FlagsFor(uint8_t packetType, bool toOpponent, bool enabled)
{
	const bool isHandshake = packetType == Code::kGgpoSyncRequestPacket || packetType == Code::kGgpoSyncReplyPacket;

	return enabled && toOpponent && !isHandshake ? Code::kSendUnreliableNoNagle : Code::kSendReliableNoNagle;
}

bool InputSendMode::Install()
{
	if (g_installed)
		return true;

	uint8_t* const site = NetcodeMap::Addresses().packetSend;

	g_installed = site != nullptr && RedirectToStub(site);
	LOG("InputSendMode: %s", g_installed ? "the mod picks how each GGPO packet is sent"
		: "could not be put in place, GGPO packets stay reliable");
	return g_installed;
}

void InputSendMode::OnFrame()
{
	if (g_sentWithoutWaiting == g_reported || NetLink::InSession())
		return;

	NetLog::Write("input packets: %ld sent without waiting for lost ones in the last match",
		g_sentWithoutWaiting - g_reported);
	g_reported = g_sentWithoutWaiting;
}

bool InputSendMode::IsInstalled()
{
	return g_installed;
}

long InputSendMode::SentWithoutWaiting()
{
	return g_sentWithoutWaiting;
}
