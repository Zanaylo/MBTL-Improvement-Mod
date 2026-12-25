#include "Network/NetplayTick.h"

#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Game/FrameWaitSkip.h"
#include "Game/Menus/WatchInProgressItem.h"
#include "Network/ConnectionTimings.h"
#include "Network/GgpoLayout.h"
#include "Network/GgpoLogCapture.h"
#include "Network/InputSendMode.h"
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
#include "Network/ReceiveGuard.h"
#include "Network/RoomDataGuard.h"
#include "Network/RollbackStats.h"
#include "Network/RoomSearchDedup.h"
#include "Network/RoomTrace.h"
#include "Network/RoomWatch/RoomWatch.h"
#include "Network/RoundTripSmoothing.h"
#include "Network/SaveStatePatch.h"
#include "Network/SpectatorCatchUp.h"
#include "Network/StandbyRecovery.h"
#include "Network/SteamClock.h"
#include "Network/SteamInterfaces.h"
#include "Network/SteamWatch.h"
#include "Network/TimeSyncPatch.h"
#include "Network/VersusCatchUp.h"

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
	NetLog::Write("settings: SharePalettes %d, ShowOnlinePalettes %d, StageHoldBack %d, "
		"JoinInProgress %d, SpectatorCatchUp %d",
		g_settings.sharePalettes, g_settings.showOnlinePalettes, g_settings.stageHoldBack,
		g_settings.joinInProgress, g_settings.spectatorCatchUp);
	NetLog::Write("pacing: HybridFrameWait %d, SkipPostPresentSleep %d, GameThreadPriority %d, D3D9LowLatency %d, "
		"DisplaySync %d (lead %.1f ms, bias %.1f ms), PumpWait %d, AsyncCgFree %d, RenderTargetPool %d",
		g_settings.hybridFrameWait, g_settings.skipPostPresentSleep, g_settings.gameThreadPriority,
		g_settings.d3d9LowLatency, g_settings.displaySync, g_settings.displaySyncLeadMs,
		g_settings.displaySyncDelayBiasMs, g_settings.pumpWait, g_settings.asyncCgFree, g_settings.renderTargetPool);
	NetLog::Write("netcode: FastMatchConnect %d, SaveStatePool %d, SmoothRoundTrip %d, TimeSyncInterval %d, "
		"TimeSyncTail %d, TimeSyncHalveGap %d, VersusCatchUp %d, StandbyErrorRecovery %d, UnreliableInputs %d", MatchConnectSpeed::IsActive(), SaveStatePatch::IsInstalled(),
		RoundTripSmoothing::IsInstalled(), g_settings.timeSyncInterval, g_settings.timeSyncTail,
		g_settings.timeSyncHalveGap, g_settings.versusCatchUp, g_settings.standbyErrorRecovery,
		InputSendMode::IsInstalled() && g_settings.unreliableInputs);
}

void InstallNetcode()
{
	NetcodeMap::Initialize();
	ReceiveGuard::Install();
	RoomDataGuard::Install();
	InputSendMode::Install();
	TimeSyncPatch::Install();
	RoundTripSmoothing::Install();
	SaveStatePatch::Install();
	MatchConnectSpeed::Install();
	RoomSearchDedup::Install();
	StandbyRecovery::Install();
	FrameWaitSkip::IsMeasured();
	GgpoLogCapture::SetEnabled(false);
}

}

void NetplayTick::Install()
{
	if (g_installed)
		return;

	NetplayMap::Initialize();
	const bool hooked = NetLink::Install();

	InstallNetcode();
	OpponentLog::Initialize();

	WriteHeader();

	NetGate::SetPeerVerifier(&PeerVerified);
	ModHandshake::Initialize();
	RoomWatch::Initialize();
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

	SteamClock::Install();

	if (!SteamWatch::IsRegistered() && SteamInterfaces::IsReady())
		SteamWatch::Register();

	ModChannel::Pump();
	ModHandshake::Update();
	RoomWatch::Update();
	RoomTrace::Update();
	SpectatorCatchUp::Update();
	WatchInProgressItem::OnFrame();
	RoundTripSmoothing::OnFrame();
	MatchConnectSpeed::OnFrame();
	RollbackStats::Update();
	VersusCatchUp::Update();
	ConnectionTimings::OnFrame();
	ReceiveGuard::OnFrame();
	RoomDataGuard::OnFrame();
	InputSendMode::OnFrame();
	OpponentLog::Update();
}

void NetplayTick::Shutdown()
{
	if (!g_installed)
		return;

	NetWorker::Stop();
}

const char* NetplayTick::StatusText()
{
	return g_status;
}
