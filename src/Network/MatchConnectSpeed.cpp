#include "Network/MatchConnectSpeed.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Network/NetLog.h"

namespace {

namespace Code = GameOffsets::NetcodeSites;

constexpr uint32_t kFastSyncRetryMs = 400;
constexpr uint32_t kLongWaitFrames = 1800;
constexpr uint32_t kLargeChunkBytes = 0x1000;
constexpr uint32_t kChunkHeaderBytes = 0x20;
constexpr uint16_t kPatientProbeTicks = 45;

// The receiver copies every Steam message into a fixed buffer of this size without checking the length.
static_assert(kLargeChunkBytes + kChunkHeaderBytes <= Code::kProfilePacketBytes);

std::vector<OperandPatch> g_patches;
bool g_available = false;
bool g_active = false;

void SetProbeInterval(uint16_t from, uint16_t to)
{
	const uintptr_t address = NetcodeMap::Addresses().connect.probeInterval;
	uint16_t current = 0;

	if (address != 0 && TryRead(address, current) && current == from)
		TryWrite(address, to);
}

}

std::vector<OperandPatch> MatchConnectSpeed::Plan(const ConnectSites& sites)
{
	std::vector<OperandPatch> patches = {
		OperandPatches::Dword(sites.syncRetry, Code::kSyncRetryMs, kFastSyncRetryMs),
		OperandPatches::Dword(sites.profileChunk, Code::kProfileChunkBytes, kLargeChunkBytes),
		OperandPatches::Dword(sites.roomWait, Code::kRoomWaitFrames, kLongWaitFrames),
	};

	for (uint8_t* site : sites.matchWaits)
		patches.push_back(OperandPatches::Dword(site, Code::kMatchWaitFrames, kLongWaitFrames));

	return patches;
}

void MatchConnectSpeed::Install()
{
	g_patches = Plan(NetcodeMap::Addresses().connect);
	g_available = OperandPatches::HoldGameBytes(g_patches);

	if (!g_available)
	{
		LOG("MatchConnectSpeed: the connection code is not the known one, left alone");
		return;
	}

	SetEnabled(g_settings.fastMatchConnect);
}

void MatchConnectSpeed::OnFrame()
{
	if (g_active)
		SetProbeInterval(Code::kProbeIntervalTicks, kPatientProbeTicks);
}

void MatchConnectSpeed::SetEnabled(bool enabled)
{
	if (!g_available || enabled == g_active)
		return;

	if (enabled)
	{
		g_active = OperandPatches::Apply(g_patches);
	}
	else
	{
		g_active = !OperandPatches::Restore(g_patches);
		SetProbeInterval(kPatientProbeTicks, Code::kProbeIntervalTicks);
	}

	LOG("MatchConnectSpeed: %s", g_active ? "on" : "off");
	NetLog::Write("fast match connection %s", g_active ? "on" : "off");
}

bool MatchConnectSpeed::IsAvailable()
{
	return g_available;
}

bool MatchConnectSpeed::IsActive()
{
	return g_active;
}
