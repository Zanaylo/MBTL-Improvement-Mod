#include "Network/NetplayTick.h"

#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Network/GgpoLayout.h"
#include "Network/GgpoLogCapture.h"
#include "Network/MatchConnectSpeed.h"
#include "Network/ModChannel.h"
#include "Network/ModHandshake.h"
#include "Network/ModPresence.h"
#include "Network/NetGate.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/NetWorker.h"
#include "Network/NetcodeMap.h"
#include "Network/NetplayMap.h"
#include "Network/OpponentLog.h"
#include "Network/RollbackStats.h"
#include "Network/RoundTripSmoothing.h"
#include "Network/SaveStatePatch.h"
#include "Network/SteamInterfaces.h"
#include "Network/SteamWatch.h"
#include "Network/TimeSyncPatch.h"

#include <cstdio>

namespace {

bool g_installed = false;
char g_status[192] = "not started";

bool PeerVerified(uint64_t id)
{
	return ModHandshake::HeardFrom(id) || ModPresence::PeerHasMod(id);
}

void WriteHeader()
{
	NetLog::Write("mod %s, GGPO player start %s, %s", MBTL_IM_VERSION, NetLink::IsHooked() ? "hooked" : "NOT hooked",
		GgpoLayout::StatusText());
	NetLog::Write("settings: SharePalettes %d, ShowOnlinePalettes %d, StageHoldBack %d, NetworkLog %d",
		g_settings.sharePalettes, g_settings.showOnlinePalettes, g_settings.stageHoldBack, g_settings.netLog);
	NetLog::Write("netcode: FastMatchConnect %d, SaveStatePool %d, SmoothRoundTrip %d, TimeSyncInterval %d, "
		"TimeSyncTail %d, TimeSyncHalveGap %d", MatchConnectSpeed::IsActive(), SaveStatePatch::IsInstalled(),
		RoundTripSmoothing::IsInstalled(), g_settings.timeSyncInterval, g_settings.timeSyncTail,
		g_settings.timeSyncHalveGap);
}

void InstallNetcode()
{
	NetcodeMap::Initialize();
	TimeSyncPatch::Install();
	RoundTripSmoothing::Install();
	SaveStatePatch::Install();
	MatchConnectSpeed::Install();
	GgpoLogCapture::SetEnabled(g_settings.netLogGgpo);
}

}

void NetplayTick::Install()
{
	if (g_installed)
		return;

	NetLog::SetEnabled(g_settings.netLog);
	NetLog::Initialize();

	NetplayMap::Initialize();
	const bool hooked = NetLink::Install();

	InstallNetcode();
	OpponentLog::Initialize();

	WriteHeader();

	NetGate::SetPeerVerifier(&PeerVerified);
	ModHandshake::Initialize();
	NetWorker::Start();

	g_installed = true;
	sprintf_s(g_status, "peer discovery %s, rollback layout %s", hooked ? "hooked" : "unavailable",
		GgpoLayout::IsResolved() ? "read" : "not read");
	LOG("NetplayTick: %s", g_status);
}

void NetplayTick::Update()
{
	NetLink::OnPresent();
	NetLink::Update();

	if (!g_installed)
		return;

	if (!SteamWatch::IsRegistered() && SteamInterfaces::IsReady())
		SteamWatch::Register();

	ModChannel::Pump();
	ModHandshake::Update();
	RoundTripSmoothing::OnFrame();
	MatchConnectSpeed::OnFrame();
	RollbackStats::Update();
	OpponentLog::Update();
}

void NetplayTick::Shutdown()
{
	if (!g_installed)
		return;

	NetWorker::Stop();
	NetLog::Shutdown();
}

const char* NetplayTick::StatusText()
{
	return g_status;
}
