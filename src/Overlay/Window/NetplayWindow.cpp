#include "Overlay/Window/NetplayWindow.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Network/GgpoLogCapture.h"
#include "Network/InputDelay.h"
#include "Network/InputDelayRule.h"
#include "Network/InputSendMode.h"
#include "Network/MatchConnectSpeed.h"
#include "Network/ModChannel.h"
#include "Network/ModHandshake.h"
#include "Network/ModPresence.h"
#include "Network/NetGate.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/NetWorker.h"
#include "Network/OpponentLog.h"
#include "Network/RollbackStats.h"
#include "Network/RoomWatch/RoomWatchHost.h"
#include "Network/RoomWatch/RoomWatchViewer.h"
#include "Network/RoundTripSmoothing.h"
#include "Network/SpectatorCatchUp.h"
#include "Network/StandbyRecovery.h"
#include "Network/SteamLink.h"
#include "Network/SteamNames.h"
#include "Network/SteamWatch.h"
#include "Network/TimeSyncPatch.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Palette/Characters.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <vector>

namespace {

constexpr float kDefaultWidth = 720.0f;
constexpr float kDefaultHeight = 560.0f;
constexpr float kPlotHeight = 70.0f;
constexpr float kSliderWidth = 240.0f;
constexpr float kLeastSmoothTop = 5.0f;
constexpr float kLeastPingTop = 60.0f;
constexpr int kSettledFrame = 300;
constexpr const char* kSection = "Netplay";

const char* CharacterName(int chara)
{
	return chara >= 0 && chara < Characters::kCount ? Characters::Name(chara) : "-";
}

void Metric(const char* label, const char* format, ...)
{
	char value[128] = {};

	va_list args;
	va_start(args, format);
	vsnprintf(value, sizeof(value), format, args);
	va_end(args);

	ImGui::TableNextColumn();
	ImGui::TextUnformatted(label);
	ImGui::TableNextColumn();
	ImGui::TextUnformatted(value);
}

void Plot(const char* label, const std::vector<float>& values, float leastTop, const char* overlay)
{
	const float top = (std::max)(leastTop, *std::max_element(values.begin(), values.end()));

	ImGui::PlotLines(label, values.data(), static_cast<int>(values.size()), 0, overlay, 0.0f, top,
		ImVec2(0.0f, Ui::Scaled(kPlotHeight)));
}

std::string NameOf(uint64_t steamId)
{
	const std::string name = SteamNames::Resolve(steamId);
	return name.empty() ? std::to_string(steamId) : name;
}

struct StartSplit
{
	int early;
	int late;
};

StartSplit SplitStart(int count)
{
	StartSplit split = {};
	int previous = 0;

	for (int i = 0; i < count; ++i)
	{
		const int total = RollbackStats::Start(i).resimulated;
		const int added = (std::max)(total - previous, 0);
		previous = total;
		(i < kSettledFrame ? split.early : split.late) += added;
	}

	return split;
}

void SetStayLevel(bool on)
{
	g_settings.versusCatchUp = on;
	Settings::SaveBool(kSection, "VersusCatchUp", on);
}

void SetUnreliableInputs(bool on)
{
	g_settings.unreliableInputs = on;
	Settings::SaveBool(kSection, "UnreliableInputs", on);
}

}

NetplayWindow::NetplayWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void NetplayWindow::BeforeDraw()
{
	const ImGuiViewport* const viewport = ImGui::GetMainViewport();
	const ImVec2 wanted = Ui::Scaled(kDefaultWidth, kDefaultHeight);

	ImGui::SetNextWindowSize(ImVec2((std::min)(wanted.x, viewport->WorkSize.x),
		(std::min)(wanted.y, viewport->WorkSize.y)), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(Ui::Scaled(420.0f, 260.0f), viewport->WorkSize);
}

void NetplayWindow::Draw()
{
	if (!ImGui::BeginTabBar("##netplaytabs"))
		return;

	struct Tab
	{
		const char* name;
		void (NetplayWindow::*draw)();
	};

	constexpr Tab tabs[] = {
		{ "Rollback", &NetplayWindow::DrawRollbackTab },
		{ "Netcode", &NetplayWindow::DrawNetcodeTab },
		{ "Room", &NetplayWindow::DrawRoomTab },
		{ "Network log", &NetplayWindow::DrawNetworkLogTab },
		{ "Opponents", &NetplayWindow::DrawOpponentsTab },
	};

	for (const Tab& tab : tabs)
	{
		if (!ImGui::BeginTabItem(tab.name))
			continue;

		(this->*tab.draw)();
		ImGui::EndTabItem();
	}

	ImGui::EndTabBar();
}

void NetplayWindow::DrawRollbackTab()
{
	if (!RollbackStats::IsNetplayActive())
	{
		UiText::Muted("This tab shows how smooth your online match is: ping, rollbacks and how far each side is "
			"behind. It only fills in during an online match.");
		ImGui::Separator();
	}

	if (NetLink::Current().custom)
		UiText::Good("An add-on is running this match's rollback.");

	DrawRollbackNumbers();
	ImGui::Separator();
	DrawRollbackPlots();
	ImGui::Separator();
	DrawStartCapture();
	ImGui::Separator();
	DrawMatchConnect();
	DrawStandbyRecovery();
}

void NetplayWindow::DrawRollbackNumbers()
{
	const RollbackStats::Sample& latest = RollbackStats::GetLatest();

	if (ImGui::BeginTable("##netplaynow", 2, ImGuiTableFlags_SizingFixedFit))
	{
		SteamLink::Sample steam = {};
		SteamLink::Take(steam);

		Metric("Netplay frame", "%d", latest.frame);
		Metric("Frames re-simulated this match", "%d", latest.resimulated);
		Metric("Re-simulated per second", "%.1f", latest.resimulatedPerSecond);
		Metric("Ping (GGPO)", latest.ping > 0 ? "%d ms" : "-", latest.ping);
		Metric("Ping (Steam)", steam.valid && steam.ping > 0 ? "%d ms" : "-", steam.ping);

		if (RoundTripSmoothing::IsPrimed())
		{
			Metric("Round trip for the time sync", "%.0f ms, %d frames", RoundTripSmoothing::SmoothedMs(),
				RoundTripSmoothing::Frames());
		}

		Metric("Frames behind (you)", "%d", latest.localFramesBehind);
		Metric("Frames behind (them)", "%d", latest.remoteFramesBehind);
		Metric("Send queue", "%d", latest.sendQueue);
		Metric("Sent", "%d kbps", latest.kbpsSent);
		Metric("Frame time", "%.2f ms", latest.frameMs);
		ImGui::EndTable();
	}

	UiText::Help("These numbers come straight from GGPO. GGPO's ping can read up to 2 frames (about 33 ms) higher "
		"than Steam's.");
}

void NetplayWindow::DrawRollbackPlots()
{
	const int count = RollbackStats::LiveCount();

	if (count <= 1)
	{
		UiText::Muted("Nothing sampled yet.");
		return;
	}

	std::vector<float> resimulated;
	std::vector<float> pings;
	resimulated.reserve(count);
	pings.reserve(count);

	for (int i = 0; i < count; ++i)
	{
		const RollbackStats::Sample& sample = RollbackStats::Live(i);
		resimulated.push_back(sample.resimulatedPerSecond);
		pings.push_back(static_cast<float>(sample.ping));
	}

	char overlay[64] = {};
	sprintf_s(overlay, "now %.1f/s", resimulated.back());
	Plot("Re-simulated/s", resimulated, kLeastSmoothTop, overlay);

	sprintf_s(overlay, "now %.0f ms", pings.back());
	Plot("Ping", pings, kLeastPingTop, overlay);
}

void NetplayWindow::DrawStartCapture()
{
	ImGui::TextUnformatted("Match start");
	UiText::Help("Rollback in the first 15 seconds of an online match.");

	const int count = RollbackStats::StartCount();

	if (count <= 1)
	{
		UiText::Muted("Nothing captured yet. It fills in when an online match starts.");
		return;
	}

	std::vector<float> resimulated;
	resimulated.reserve(count);

	for (int i = 0; i < count; ++i)
		resimulated.push_back(RollbackStats::Start(i).resimulatedPerSecond);

	char overlay[64] = {};
	sprintf_s(overlay, "%d frames captured%s", count, RollbackStats::StartCaptureComplete() ? "" : " (filling)");
	Plot("Start re-simulated/s", resimulated, kLeastSmoothTop, overlay);

	const StartSplit split = SplitStart(count);
	ImGui::Text("First 5 s: %d re-simulated frames     After that: %d", split.early, split.late);

	if (split.early > split.late * 2)
		UiText::Warn("Most re-simulation came at the start. The connection settled after that.");

	if (ImGui::Button("Capture the next match start"))
		RollbackStats::ClearStartCapture();
}

void NetplayWindow::DrawMatchConnect()
{
	ImGui::TextUnformatted("Match connection speed & timeouts");
	UiText::Help("Sends your profile in bigger pieces before a match and waits longer for a slow opponent. Works "
		"against unmodded opponents too.");

	if (!MatchConnectSpeed::IsAvailable())
	{
		UiText::Muted("Not available on this game version.");
		return;
	}

	bool fast = g_settings.fastMatchConnect;

	if (!ImGui::Checkbox("Faster match connect and high-ping timeout fix", &fast))
		return;

	g_settings.fastMatchConnect = fast;
	MatchConnectSpeed::SetEnabled(fast);
	Settings::SaveBool(kSection, "FastMatchConnect", fast);
}

void NetplayWindow::DrawNetcodeTab()
{
	UiText::Help("These change how long your game waits for the opponent. They work against anyone, with or without "
		"the mod.");

	DrawInputDelay();
	ImGui::Separator();
	DrawNetcodeStatus();
	ImGui::Separator();

	bool changed = DrawNetcodeOptions();

	ImGui::Separator();
	DrawVersusCatchUp();
	DrawUnreliableInputs();
	ImGui::Separator();
	ImGui::BeginDisabled(NetcodeChoice::IsGameDefault(m_netcode) && !g_settings.versusCatchUp &&
		!g_settings.unreliableInputs);

	if (ImGui::Button("Use Melty Blood's native netcode"))
	{
		m_netcode = NetcodeChoice::GameDefaults();
		SetStayLevel(false);
		SetUnreliableInputs(false);
		changed = true;
	}

	ImGui::EndDisabled();

	if (changed)
		NetcodeChoice::Save(m_netcode);
}

void NetplayWindow::DrawVersusCatchUp()
{
	bool stayLevel = g_settings.versusCatchUp;

	if (ImGui::Checkbox("Stay level with the opponent", &stayLevel))
		SetStayLevel(stayLevel);

	UiText::Help("Keeps both games on the same frame, so neither player gets most of the rollback. It works even if the "
		"opponent has no mod, and replaces the two options about holds above. Restart the game after changing it. GekkoNet "
		"matches use their own version.\nGame default: off.");
}

void NetplayWindow::DrawUnreliableInputs()
{
	if (!InputSendMode::IsInstalled())
		return;

	bool unreliable = g_settings.unreliableInputs;

	if (ImGui::Checkbox("Don't hold inputs back when a packet is lost", &unreliable))
		SetUnreliableInputs(unreliable);

	UiText::Help("The game makes every later input wait until a lost packet is sent again. With this on, the next packet "
		"covers the loss. It helps the opponent see your moves on time, and helps you when the opponent also has it on. "
		"GekkoNet matches already work this way.\nGame default: off.");
}

void NetplayWindow::DrawStandbyRecovery()
{
	if (!StandbyRecovery::IsInstalled())
		return;

	bool recover = g_settings.standbyErrorRecovery;

	if (ImGui::Checkbox("Keep searching after a matchmaking error", &recover))
	{
		StandbyRecovery::SetEnabled(recover);
		Settings::SaveBool(kSection, "StandbyErrorRecovery", recover);
	}

	UiText::Help("While you wait for a ranked match in training, a search error puts you back in the queue instead of "
		"ending the search. It gives up after 5 errors in a minute.\nGame default: off.");
}

void NetplayWindow::DrawInputDelay()
{
	int frames = InputDelay::Frames();

	if (frames == InputDelay::kUnread)
	{
		UiText::Warn("Input delay can't be read on this game version.");
		return;
	}

	const bool canChange = InputDelay::CanChange();

	ImGui::BeginDisabled(!canChange);
	Ui::SetItemWidth(kSliderWidth);

	if (ImGui::SliderInt("Input delay", &frames, InputDelayRule::kFewestFrames, InputDelayRule::kMostFrames,
		"%d frames", ImGuiSliderFlags_AlwaysClamp))
	{
		InputDelay::SetFrames(frames);
	}

	ImGui::EndDisabled();
	UiText::Help("Same as the game's own input delay option. More delay means fewer rollbacks but slower controls.\n"
		"Applies from your next match.");

	if (!canChange)
		UiText::Muted("Can't change during a match.");
}

void NetplayWindow::DrawNetcodeStatus()
{
	if (NetcodeChoice::IsGameDefault(m_running))
		UiText::Muted("Running now: Melty Blood's native netcode.");
	else
		UiText::Good("Running now: the mod's netcode changes.");

	if (!NetcodeChoice::Same(m_running, m_netcode))
		UiText::Warn("Restart the game to use these settings. The netcode changes are put in place when the game starts.");
}

bool NetplayWindow::DrawNetcodeOptions()
{
	bool changed = ImGui::Checkbox("Smooth the round trip the time sync reads", &m_netcode.smoothRoundTrip);
	UiText::Help("A shaky ping makes the game wait when it doesn't need to. This evens the ping out first.\n"
		"Game default: off.");

	Ui::SetItemWidth(kSliderWidth);
	ImGui::SliderInt("Time sync check", &m_netcode.timeSyncInterval, TimeSyncPatch::kShortestInterval,
		TimeSyncPatch::kGameInterval, "every %d frames", ImGuiSliderFlags_AlwaysClamp);
	changed |= ImGui::IsItemDeactivatedAfterEdit();
	UiText::Help("How often the game checks if you're ahead of the opponent and waits for them.\n"
		"Game default: every 240 frames (4 s).");

	ImGui::BeginDisabled(g_settings.versusCatchUp);
	changed |= ImGui::Checkbox("Keep the game's follow-up holds", &m_netcode.timeSyncTail);
	UiText::Help("After waiting once, the game keeps waiting a bit more for a while. Off removes those extra waits.\n"
		"Game default: on.");

	changed |= ImGui::Checkbox("Hold for half the lead, as stock GGPO", &m_netcode.timeSyncHalveGap);
	UiText::Help("The game waits out your whole lead, so both sides can end up taking turns waiting. This waits only "
		"half, like normal GGPO.\nGame default: off.");
	ImGui::EndDisabled();

	return changed;
}

void NetplayWindow::DrawRoomTab()
{
	ImGui::TextUnformatted("Who in the room has the mod");
	UiText::Help("Shows who in the room has the mod and GekkoNet. Both players need GekkoNet for a match to use it.");
	DrawMods();

	ImGui::Separator();
	ImGui::TextUnformatted("Watching matches in progress");
	UiText::Help("Adds 'Watch Match in Progress' to the in-game room menu when a match is already running.");

	bool joinInProgress = g_settings.joinInProgress;
	if (ImGui::Checkbox("Let room members join matches in progress", &joinInProgress))
	{
		g_settings.joinInProgress = joinInProgress;
		Settings::SaveBool(kSection, "JoinInProgress", joinInProgress);
	}

	bool catchUp = g_settings.spectatorCatchUp;
	if (ImGui::Checkbox("Fast-forward spectator catch-up", &catchUp))
	{
		g_settings.spectatorCatchUp = catchUp;
		Settings::SaveBool(kSection, "SpectatorCatchUp", catchUp);
	}

	if (RoomWatchHost::IsHosting())
		UiText::Good("Sharing this match (%d late watcher(s)).", RoomWatchHost::Watchers());
	else if (RoomWatchViewer::IsBusy())
		UiText::Good("Status: %s%s", RoomWatchViewer::StatusText(), SpectatorCatchUp::IsCatchingUp() ? " (catching up)" : "");

	ImGui::Separator();
	ImGui::TextUnformatted("Your opponent's mod");
	UiText::Help("Shows if your opponent has the mod. Palettes are only sent to opponents who do.");

	switch (ModHandshake::GetPeerState())
	{
	case ModHandshake::Peer_Modded:
		UiText::Good("%s", ModHandshake::StatusText());
		break;
	case ModHandshake::Peer_Unmodded:
		UiText::Warn("%s", ModHandshake::StatusText());
		break;
	default:
		UiText::Muted("%s", ModHandshake::StatusText());
		break;
	}
}

void NetplayWindow::DrawMods()
{
	if (!ModPresence::InRoom())
	{
		UiText::Muted("Join a room to see this.");
		return;
	}

	UiText::Good("%d of %d in this room have the mod, %d with GekkoNet", ModPresence::ModCount(),
		ModPresence::RoomSize(), ModPresence::GekkoCount());

	ModPresence::Member member = {};

	for (int i = 0; ModPresence::MemberAt(i, member); ++i)
	{
		if (member.id == 0)
			continue;

		const std::string name = NameOf(member.id);

		if (member.hasMod)
			UiText::Good("  %s (%s%s)", name.c_str(), member.version, member.hasGekko ? " + GekkoNet" : "");
		else if (member.hasGekko)
			UiText::Good("  %s (GekkoNet)", name.c_str());
		else
			UiText::Muted("  %s (no mod)", name.c_str());
	}
}

void NetplayWindow::DrawNetworkLogTab()
{
	ImGui::TextUnformatted("Network log");
	UiText::Help("Connection info is part of the mod's log, on the lines that start with \"net\".");

	if (LoggerEnabled())
		UiText::Muted("%s", GetLogFilePath().c_str());

	if (GetDroppedLogLines() > 0)
		UiText::Warn("%u line(s) were dropped because they came faster than the file was written.", GetDroppedLogLines());

	if (IsLogFull())
		UiText::Warn("The log reached its size limit for this session.");

	ImGui::Separator();
	ImGui::TextUnformatted("How the mod stays out of the connection");
	UiText::Muted("Steam listener: %s, %d event kind(s)", SteamWatch::IsRegistered() ? "on" : "not yet",
		SteamWatch::Registered());
	UiText::Muted("Steam work thread: %s, slowest job %.1f ms", NetWorker::IsRunning() ? "running" : "stopped",
		NetWorker::SlowestJobMs());
	UiText::Muted("Mod packets waiting: %d, sent to the opponent this match: %d B", ModChannel::Queued(),
		NetGate::PeerBytesThisSession());

	ImGui::Separator();
	DrawConnection();
}

void NetplayWindow::DrawConnection()
{
	ImGui::TextUnformatted("Connection");

	const NetLink::Snapshot& link = NetLink::Current();

	if (!link.hasPeer)
	{
		UiText::Muted("No match connected.");
		return;
	}

	if (!ImGui::BeginTable("##connection", 2, ImGuiTableFlags_SizingFixedFit))
		return;

	SteamLink::Sample steam = {};
	SteamLink::Take(steam);

	Metric("Opponent", "%s", NameOf(link.peer.id).c_str());
	Metric("GGPO endpoint", "%s", NetLink::StateName(link.peer.state));
	Metric("GGPO ping", "%d ms", link.peer.ping);
	Metric("Inputs not yet acknowledged", "%d", link.peer.pending);

	if (steam.valid && steam.peer == link.peer.id)
	{
		Metric("Route", "%s", steam.usingRelay ? "Steam relay" : "direct");
		Metric("Steam send queue", "%d B, %d packet(s)", steam.bytesQueued, steam.packetsQueued);
		Metric("Steam ping", steam.messagesRead && steam.ping > 0 ? "%d ms" : "-", steam.ping);
		Metric("Link quality", "%.0f%% here, %.0f%% there", steam.qualityLocal * 100.0f, steam.qualityRemote * 100.0f);
		Metric("Relay network", "%s", SteamLink::AvailabilityName(steam.relayAvailability));
	}

	ImGui::EndTable();
}

void NetplayWindow::DrawOpponentsTab()
{
	const int count = OpponentLog::Count();

	ImGui::Text("%d opponent(s) recorded", count);
	UiText::Help("Everyone you played online. Saved only on your PC.");

	if (count == 0)
	{
		UiText::Muted("Play someone online and they appear here.");
		return;
	}

	if (!ImGui::BeginTable("##opponents", 5,
		ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
	{
		return;
	}

	for (const char* column : { "Name", "Sets", "Last match", "Ping", "Last seen" })
		ImGui::TableSetupColumn(column);

	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableHeadersRow();

	for (int i = 0; i < count; ++i)
	{
		const OpponentLog::Entry& entry = *OpponentLog::Get(i);

		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::TextUnformatted(entry.name[0] != '\0' ? entry.name : "[unknown]");

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%llu", static_cast<unsigned long long>(entry.steamId));

		ImGui::TableNextColumn();
		ImGui::Text("%d", entry.encounters);
		ImGui::TableNextColumn();
		ImGui::Text("%s vs %s", CharacterName(entry.lastCharaLeft), CharacterName(entry.lastCharaRight));
		ImGui::TableNextColumn();

		if (entry.bestPing > 0)
			ImGui::Text("%d ms (best %d)", entry.lastPing, entry.bestPing);
		else
			ImGui::TextUnformatted("-");

		ImGui::TableNextColumn();
		ImGui::TextUnformatted(entry.lastSeen);
	}

	ImGui::EndTable();
}
