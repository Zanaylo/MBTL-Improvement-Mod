#include "Network/RoomWatch/RoomWatchViewer.h"

#include "Addons/AddonManager.h"
#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Network/ModChannel.h"
#include "Network/ModPresence.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/RoomWatch/NextMatchRule.h"
#include "Network/RoomWatch/PostMatchBarrierRule.h"
#include "Network/RoomWatch/RoomPicks.h"
#include "Network/RoomWatch/SeatedPlayers.h"
#include "Network/RoomWatch/RoomWatchWire.h"
#include "Network/RoomWatch/WatchOffers.h"
#include "Network/SpectatorStore.h"
#include "Network/SteamInterfaces.h"
#include "Stages/StageTable.h"

#include <Windows.h>

#include <algorithm>
#include <climits>
#include <cstring>
#include <vector>

namespace {

typedef void(__cdecl* RoomStepFn)();

enum class State
{
	Idle,
	Asking,
	Entering,
	Watching,
};

constexpr int kAsks = 5;
constexpr DWORD kAskEveryMs = 1000;
constexpr DWORD kReadyEveryMs = 500;
constexpr DWORD kAckEveryMs = 500;
constexpr DWORD kBarrierGraceMs = 2000;
constexpr DWORD kPostMatchBarrierGraceMs = 2500;
// The room owner waits for every member at the same barrier and drops the room at 60 s, so moving on early can hold it.
constexpr DWORD kPostMatchBarrierSharedGraceMs = 45000;
constexpr DWORD kEnterTimeoutMs = 45000;
constexpr DWORD kNextMatchWindowMs = 12000;
constexpr DWORD kMessageTtlMs = 5000;
constexpr DWORD kAckTtlMs = 1000;
constexpr int32_t kStockStage = 1;
constexpr int32_t kRematchOverrideStage = 2;

State g_state = State::Idle;
uint64_t g_host = 0;
std::vector<uint64_t> g_candidates;
int g_asks = 0;
DWORD g_askedAt = 0;
DWORD g_enteredAt = 0;
DWORD g_readyAt = 0;
DWORD g_ackedAt = 0;
DWORD g_barrierSeenAt = 0;
PostMatchBarrierRule g_postMatchBarrier(kPostMatchBarrierGraceMs, kPostMatchBarrierSharedGraceMs);
bool g_sessionSeen = false;
bool g_endpointAdded = false;
bool g_setupFinished = false;
bool g_hostLeftDuringEnter = false;
bool g_customStreamReleased = false;
bool g_useGekkoStream = false;
SeatedPlayers g_seatedPlayers;
int g_savedRemoteSide = 0;
int32_t g_safeStage = kStockStage;
NextMatchRule g_nextMatch(kNextMatchWindowMs);
bool g_skipVersusScreen = false;
RoomWatchWire::Accepted g_accepted = {};
WatchOffers g_offers;
char g_status[192] = "not watching";

uintptr_t Rva(uintptr_t rva)
{
	return GetGameBaseAddress() + rva;
}

int ReadGameInt(uintptr_t rva)
{
	int value = 0;
	TryReadMemory(&value, reinterpret_cast<const void*>(Rva(rva)), sizeof(value));
	return value;
}

bool WriteGameInt(uintptr_t rva, int value)
{
	return TryWriteMemory(reinterpret_cast<void*>(Rva(rva)), &value, sizeof(value));
}

bool WriteGameByte(uintptr_t rva, uint8_t value)
{
	return TryWriteMemory(reinterpret_cast<void*>(Rva(rva)), &value, sizeof(value));
}

void Become(State state, const char* status)
{
	g_state = state;
	strncpy_s(g_status, status, _TRUNCATE);
	LOG("RoomWatchViewer: %s", g_status);
	NetLog::Write("room watch viewer: %s", g_status);
}

void SendTo(uint64_t to, RoomWatchWire::Type type, uint8_t detail = 0)
{
	const RoomWatchWire::Message message = RoomWatchWire::Make(type, detail);
	ModChannel::SendDirectTo(to, &message, sizeof(message), kMessageTtlMs, "room watch");
}

bool IsLocalGekkoEnabled()
{
	const AddonManager::Record* const addon = AddonManager::Find("gekkonet");
	return addon != nullptr && addon->loaded && addon->enabled &&
		Ini::GetInt("Addon.gekkonet", "Enabled", 1, Settings::IniPath().c_str()) != 0;
}

void Stop(const char* status)
{
	if (g_host != 0 && !g_customStreamReleased)
		SendTo(g_host, RoomWatchWire::Type_Leave);

	g_host = 0;
	g_candidates.clear();
	g_seatedPlayers.Clear();
	g_hostLeftDuringEnter = false;
	g_customStreamReleased = false;
	g_useGekkoStream = false;
	SpectatorStore::SetFeedOnly(false);
	SpectatorStore::Hold(false);
	SpectatorStore::SetActive(false);
	Become(State::Idle, status);
}

bool IsIndividualSteamId(uint64_t id)
{
	return ((id >> 56) & 0xff) == 1 && ((id >> 52) & 0x0f) == 1;
}

uint64_t ReadRoomMemberSteamId(uint16_t member)
{
	if (member >= GameOffsets::RoomWatch::kRoomMembers)
		return 0;

	int16_t memberVer = 0;
	uint16_t netIdx = 0;
	const uintptr_t stride = static_cast<uintptr_t>(member) * GameOffsets::RoomWatch::kRoomMemberStride;

	if (!TryReadMemory(&memberVer, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomMemberVerBase + stride)),
		sizeof(memberVer)) ||
		!TryReadMemory(&netIdx, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomMemberNetIdxBase + stride)),
			sizeof(netIdx)) ||
		netIdx >= GameOffsets::RoomWatch::kRoomMembers)
	{
		return 0;
	}

	const uintptr_t netEntry = Rva(GameOffsets::RoomWatch::kRoomNetTable) +
		static_cast<uintptr_t>(netIdx) * GameOffsets::RoomWatch::kRoomNetStride;
	int16_t netVer = 0;
	uint64_t id = 0;

	if (!TryReadMemory(&netVer, reinterpret_cast<const void*>(netEntry + GameOffsets::RoomWatch::kRoomNetVerOffset),
		sizeof(netVer)) ||
		netVer != memberVer ||
		!TryReadMemory(&id, reinterpret_cast<const void*>(netEntry + GameOffsets::RoomWatch::kRoomNetSteamIdOffset),
			sizeof(id)) ||
		!IsIndividualSteamId(id))
	{
		return 0;
	}

	return id;
}

void CaptureSeatedPlayers()
{
	uint16_t order[2] = {};
	TryReadMemory(order, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomOrder)), sizeof(order));

	const SeatedPlayers::Ids ids = { ReadRoomMemberSteamId(order[0]), ReadRoomMemberSteamId(order[1]) };
	g_seatedPlayers.Set(ids);

	NetLog::Write("room watch viewer: seated players %u/%u are %llu and %llu", static_cast<unsigned>(order[0]),
		static_cast<unsigned>(order[1]), static_cast<unsigned long long>(ids[0]), static_cast<unsigned long long>(ids[1]));
}

void KeepPlayersShown()
{
	g_seatedPlayers.KeepShown(Rva(GameOffsets::RoomWatch::kPlayerInfo));
}

bool IsCandidate(uint64_t id)
{
	return std::find(g_candidates.begin(), g_candidates.end(), id) != g_candidates.end();
}

bool IsInCurrentLobby(uint64_t id)
{
	return ModPresence::InRoom() && ModPresence::HasMember(id);
}

uint64_t ReadSeatedHostSteamId()
{
	uint16_t first = 0;

	if (!TryReadMemory(&first, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomOrder)), sizeof(first)))
		return 0;

	return ReadRoomMemberSteamId(first);
}

bool IsValidAccepted(const RoomWatchWire::Accepted& accepted)
{
	const bool validSides = (accepted.localSide == 0 || accepted.localSide == 1) &&
		(accepted.remoteSide == 0 || accepted.remoteSide == 1) &&
		accepted.localSide != accepted.remoteSide;

	return validSides && accepted.confirmed >= -1 && RoomPicks::AreValid(accepted.picks);
}

int32_t SafeStageFor(int32_t stage)
{
	if (stage > 0 && (stage < StageTable::kStockNumbers || StageTable::RecordAt(stage) != 0))
		return stage;

	return kStockStage;
}

std::vector<uint64_t> RoomMembersWithMod()
{
	const uint64_t self = SteamInterfaces::GetOwnSteamId();
	std::vector<uint64_t> found;
	ModPresence::Member member = {};

	for (int i = 0; ModPresence::MemberAt(i, member); ++i)
	{
		if (member.hasMod && member.id != 0 && member.id != self)
			found.push_back(member.id);
	}

	return found;
}

bool IsSeated()
{
	uint16_t order[2] = {};
	uint16_t local = 0;

	TryReadMemory(order, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomOrder)), sizeof(order));
	TryReadMemory(&local, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomLocalMember)), sizeof(local));

	return local == order[0] || local == order[1];
}

bool IsRoomOwner()
{
	uint16_t local = 0;
	uint16_t owner = GameOffsets::RoomWatch::kRoomNoOwner;

	if (!TryReadMemory(&local, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomLocalMember)), sizeof(local)) ||
		!TryReadMemory(&owner, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomOwner)), sizeof(owner)))
	{
		return true;
	}

	return owner == GameOffsets::RoomWatch::kRoomNoOwner || local == owner;
}

// The owner sends each barrier only to members with this flag, and it comes back only once everyone is idle. A late
// spectator lacks it: no barrier ever opens, and the loser's seat may already be theirs, so the room waits on them.
bool OwnerWaitsForThisMachine()
{
	uint16_t local = 0;
	uint8_t takesPart = 0;

	if (!TryReadMemory(&local, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomLocalMember)), sizeof(local)) ||
		local >= GameOffsets::RoomWatch::kRoomMembers ||
		!TryReadMemory(&takesPart, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomMemberTakesPartBase +
			static_cast<uintptr_t>(local) * GameOffsets::RoomWatch::kRoomMemberStride)), sizeof(takesPart)))
	{
		return true;
	}

	return takesPart != 0;
}

void LogRoomState(const char* when)
{
	NetLog::Write("room watch viewer: %s: room task 0x%x, scene %d, network exit stage %d, kind %d, online %d, sides "
		"%d/%d, seed %d, stage %d, bgm %d", when, ReadGameInt(GameOffsets::RoomWatch::kRoomTaskState),
		ReadGameInt(GameOffsets::RoomWatch::kSceneId), ReadGameInt(GameOffsets::RoomWatch::kNetworkExitStage),
		ReadGameInt(GameOffsets::RoomWatch::kMatchKind), ReadGameInt(GameOffsets::RoomWatch::kOnlineMatchFlag) & 0xff,
		ReadGameInt(GameOffsets::RoomWatch::kMatchLocalSide), ReadGameInt(GameOffsets::RoomWatch::kMatchRemoteSide),
		ReadGameInt(GameOffsets::RoomWatch::kMatchSeedCounter), ReadGameInt(GameOffsets::RoomWatch::kBgPendingNumber),
		ReadGameInt(GameOffsets::RoomWatch::kBattleBgm));
}

bool WriteMatchSeed(int32_t seed)
{
	return WriteGameInt(GameOffsets::RoomWatch::kMatchSeedCounter, seed) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchSeedA, seed) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchSeedB, seed) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchSeedC, seed);
}

bool TakeHostSides(const RoomWatchWire::Accepted& accepted)
{
	g_savedRemoteSide = ReadGameInt(GameOffsets::RoomWatch::kMatchRemoteSide);

	return WriteGameInt(GameOffsets::RoomWatch::kMatchLocalSide, accepted.localSide) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchRemoteSide, accepted.remoteSide);
}

bool ReturnToSpectatorSides()
{
	return WriteGameInt(GameOffsets::RoomWatch::kMatchLocalSide, GameOffsets::RoomWatch::kMatchSpectatorSide) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchRemoteSide, g_savedRemoteSide) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchSideFlag, 1) &&
		WriteGameInt(GameOffsets::RoomWatch::kMatchViewSide, GameOffsets::RoomWatch::kMatchViewSpectator);
}

bool RunRoomStep(uintptr_t rva)
{
	__try
	{
		reinterpret_cast<RoomStepFn>(Rva(rva))();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}

	return true;
}

bool JoinAsRoomSpectator()
{
	return RunRoomStep(GameOffsets::RoomWatch::kFnRoomSpectatorPrepare) &&
		RunRoomStep(GameOffsets::RoomWatch::kFnRoomRulesToBattle) &&
		RunRoomStep(GameOffsets::RoomWatch::kFnRoomMatchStarting);
}

bool LeaveRoomScreenForBattle()
{
	const uint8_t zeroCommand[20] = {};

	return WriteGameInt(GameOffsets::RoomWatch::kMatchKind, GameOffsets::RoomWatch::kMatchKindRoom) &&
		WriteGameByte(GameOffsets::RoomWatch::kOnlineMatchFlag, 1) &&
		TryWriteMemory(reinterpret_cast<void*>(Rva(GameOffsets::RoomWatch::kNetworkCommand)), zeroCommand,
			sizeof(zeroCommand)) &&
		WriteGameInt(GameOffsets::RoomWatch::kNetworkCommand, GameOffsets::RoomWatch::kNetworkCommandRoomBattle) &&
		WriteGameInt(GameOffsets::RoomWatch::kNetworkCommandSkipVersus, g_skipVersusScreen ? 1 : 0) &&
		WriteGameInt(GameOffsets::RoomWatch::kNetworkExitResult, GameOffsets::RoomWatch::kNetworkExitResultRoom) &&
		WriteGameInt(GameOffsets::RoomWatch::kNetworkExitStage, GameOffsets::RoomWatch::kNetworkExitStageDispatch);
}

bool IsRoomIdle(int task)
{
	return task == GameOffsets::RoomWatch::kRoomTaskIdle ||
		task == GameOffsets::RoomWatch::kRoomTaskWaitingForMatch;
}

const char* EntryBlocker()
{
	if (ReadGameInt(GameOffsets::RoomWatch::kSceneId) != GameOffsets::RoomWatch::kSceneNetwork)
		return "you need to be on the room screen";

	if (!IsRoomIdle(ReadGameInt(GameOffsets::RoomWatch::kRoomTaskState)))
		return "the room is not in a match this build knows how to join";

	if (IsSeated())
		return "you are one of the players";

	// The question is only answered on the room screen; carried into the battle it keeps the game's leave menu shut.
	if (ReadGameInt(GameOffsets::RoomWatch::kRoomQuestion) != GameOffsets::RoomWatch::kRoomQuestionNone)
		return "the room is asking you something, answer it first";

	return nullptr;
}

void Enter(const RoomWatchWire::Accepted& accepted)
{
	LogRoomState("before entering");

	const char* const blocker = EntryBlocker();

	if (blocker != nullptr)
	{
		Stop(blocker);
		return;
	}

	g_accepted = accepted;
	g_safeStage = SafeStageFor(accepted.stage);
	g_setupFinished = false;
	g_hostLeftDuringEnter = false;
	g_customStreamReleased = false;
	CaptureSeatedPlayers();

	if (g_safeStage != accepted.stage)
	{
		NetLog::Write("room watch viewer: host stage %d is not installed locally, using stage %d",
			accepted.stage, g_safeStage);
	}

	const bool copiedData =
		TryWriteMemory(reinterpret_cast<void*>(Rva(GameOffsets::RoomWatch::kRoomMatchPicks)), accepted.picks,
			sizeof(accepted.picks)) &&
		TryWriteMemory(reinterpret_cast<void*>(Rva(GameOffsets::RoomWatch::kRoomRulesBytes)), accepted.rules,
			sizeof(accepted.rules)) &&
		WriteMatchSeed(accepted.seed);

	// case 7 indexes pad arrays by MatchLocalSide/MatchRemoteSide before scene 15 opens, so hold the
	// host's 0/1 sides across room exit and restore spectator sides once scene 15 arrives.
	if (!copiedData || !TakeHostSides(accepted) || !JoinAsRoomSpectator() ||
		!WriteGameInt(GameOffsets::RoomWatch::kRoomRematchFlag, kRematchOverrideStage) ||
		!WriteGameInt(GameOffsets::RoomWatch::kRoomRematchStage, g_safeStage) ||
		!WriteGameInt(GameOffsets::RoomWatch::kRoomRematchBgm, accepted.bgm) ||
		!LeaveRoomScreenForBattle())
	{
		Stop("the game refused the room's spectator steps");
		return;
	}

	g_enteredAt = GetTickCount();
	g_barrierSeenAt = 0;
	g_sessionSeen = false;
	g_postMatchBarrier.Arm();
	g_nextMatch.OnWatchStarted();

	LogRoomState("after the room's spectator steps");
	Become(State::Entering, "joining the match in progress");
}

void AskToBeAdded(DWORD now)
{
	if (g_useGekkoStream || g_host == 0 || g_endpointAdded || g_hostLeftDuringEnter ||
		(g_readyAt != 0 && now - g_readyAt < kReadyEveryMs))
	{
		return;
	}

	g_readyAt = now;
	SendTo(g_host, RoomWatchWire::Type_Ready);
}

void OnAccepted(uint64_t from, const uint8_t* data, int size)
{
	if (g_state != State::Asking || !IsCandidate(from) || size < static_cast<int>(sizeof(RoomWatchWire::Accepted)))
		return;

	const uint64_t seatedHost = ReadSeatedHostSteamId();

	if (seatedHost != 0 && from != seatedHost)
		return;

	RoomWatchWire::Accepted accepted = {};
	memcpy(&accepted, data, sizeof(accepted));

	if (!IsValidAccepted(accepted))
	{
		NetLog::Write("room watch viewer: rejected malformed Accepted from %llu (sides %d/%d, confirmed %d)",
			static_cast<unsigned long long>(from), accepted.localSide, accepted.remoteSide, accepted.confirmed);
		return;
	}

	g_host = from;

	for (uint64_t other : g_candidates)
	{
		if (other != from)
			SendTo(other, RoomWatchWire::Type_Leave);
	}

	g_useGekkoStream = (accepted.message.detail & RoomWatchWire::kDetailCustomBackend) != 0 && IsLocalGekkoEnabled();
	NetLog::Write("room watch viewer: %llu hosts the match (%s), confirmed frame %d",
		static_cast<unsigned long long>(from), g_useGekkoStream ? "GekkoNet stream" : "mod stream", accepted.confirmed);

	if (g_useGekkoStream)
	{
		SpectatorStore::Hold(false);
		SpectatorStore::SetActive(false);
	}

	g_readyAt = 0;
	g_endpointAdded = false;
	AskToBeAdded(GetTickCount());
	Enter(accepted);
}

void OnAdded(uint64_t from, const uint8_t* data, int size)
{
	if (from != g_host || size < static_cast<int>(sizeof(RoomWatchWire::Added)))
		return;

	RoomWatchWire::Added added = {};
	memcpy(&added, data, sizeof(added));

	g_endpointAdded = added.result == 0;

	if (g_endpointAdded && added.cursor == -2)
		SpectatorStore::SetFeedOnly(true);

	NetLog::Write("room watch viewer: the host %s this machine as a %s spectator (result %d, cursor %d)",
		g_endpointAdded ? "added" : "could NOT add",
		(g_endpointAdded && added.cursor == -2) ? "confirmed-input" : "GGPO",
		added.result, added.cursor);
}

void OnHistory(uint64_t from, const uint8_t* data, int size)
{
	if (from != g_host || size < static_cast<int>(sizeof(RoomWatchWire::History)))
		return;

	RoomWatchWire::History header = {};
	memcpy(&header, data, sizeof(header));

	if (header.count == 0 || header.count > RoomWatchWire::kMostFramesPerBatch ||
		header.bytes == 0 || header.bytes > RoomWatchWire::kInputBytes ||
		header.first < 0 || header.first > INT_MAX - static_cast<int>(header.count))
	{
		return;
	}

	const size_t expected = sizeof(header) + static_cast<size_t>(header.count) * static_cast<size_t>(header.bytes);

	if (static_cast<size_t>(size) < expected)
		return;

	SpectatorStore::StoreHistory(header.first, header.count, header.bytes, data + sizeof(header));
}

void OnHostLeft(uint64_t from)
{
	if (from != g_host || g_state == State::Idle)
		return;

	if (g_state == State::Watching)
	{
		g_nextMatch.OnMatchOver();
		SpectatorStore::MarkHostEnded();
		NetLog::Write("room watch viewer: the host's match ended, playing the rest from %d stored frame(s)",
			SpectatorStore::Contiguous() + 1);
		return;
	}

	if (g_state == State::Entering)
	{
		const bool stillOnRoomScreen =
			ReadGameInt(GameOffsets::RoomWatch::kSceneId) == GameOffsets::RoomWatch::kSceneNetwork &&
			ReadGameInt(GameOffsets::RoomWatch::kNetworkExitStage) != GameOffsets::RoomWatch::kNetworkExitStageDispatch;

		if (!stillOnRoomScreen)
		{
			g_hostLeftDuringEnter = true;
			g_nextMatch.OnMatchOver();
			SpectatorStore::MarkHostEnded();
			NetLog::Write("room watch viewer: the host's match ended while entering, letting the session close cleanly");
			return;
		}
	}

	Stop("the host stopped sharing the match");
}

void Ask(DWORD now)
{
	if (g_askedAt != 0 && now - g_askedAt < kAskEveryMs)
		return;

	if (g_asks >= kAsks)
	{
		Stop("the first player needs the mod with 'Let room members join matches in progress' on");
		return;
	}

	++g_asks;
	g_askedAt = now;

	const uint8_t detail = IsLocalGekkoEnabled() ? RoomWatchWire::kDetailCustomBackend : 0;

	for (uint64_t candidate : g_candidates)
		SendTo(candidate, RoomWatchWire::Type_Join, detail);
}

void SendAck(DWORD now)
{
	if (g_useGekkoStream || g_hostLeftDuringEnter || g_customStreamReleased || now - g_ackedAt < kAckEveryMs)
		return;

	g_ackedAt = now;

	RoomWatchWire::Ack ack = {};
	ack.message = RoomWatchWire::Make(RoomWatchWire::Type_Ack, 0);
	ack.contiguous = SpectatorStore::Contiguous();
	ack.firstLive = SpectatorStore::FirstLive();
	ModChannel::SendDirectTo(g_host, &ack, sizeof(ack), kAckTtlMs, "room watch ack");
}

void ForceBattleReady()
{
	const int pad = ReadGameInt(GameOffsets::RoomWatch::kNetplayPadSlot);

	WriteGameByte(GameOffsets::RoomWatch::kExternalInputFlag, 1);
	WriteGameInt(GameOffsets::RoomWatch::kExternalInputExtra, 0);
	WriteGameInt(GameOffsets::RoomWatch::kNetplayPadSlotA, pad);
	WriteGameInt(GameOffsets::RoomWatch::kNetplayPadOwnerA, 0);
	WriteGameInt(GameOffsets::RoomWatch::kNetplayPadOwnerB, 1);
	WriteGameInt(GameOffsets::RoomWatch::kNetplayPadSlotB, pad != 0 ? 1 : 0);
	WriteGameInt(GameOffsets::RoomWatch::kRoomTaskState, GameOffsets::RoomWatch::kRoomTaskBattle);
}

void PassBarrier(DWORD now)
{
	if (ReadGameInt(GameOffsets::RoomWatch::kRoomTaskState) != GameOffsets::RoomWatch::kRoomTaskBarrier)
	{
		g_barrierSeenAt = 0;
		return;
	}

	if (g_barrierSeenAt == 0)
	{
		g_barrierSeenAt = now;
		LogRoomState("the room reached its last barrier");
		return;
	}

	if (!g_hostLeftDuringEnter && OwnerWaitsForThisMachine() && now - g_barrierSeenAt < kBarrierGraceMs)
		return;

	ForceBattleReady();
	LogRoomState("the room's last barrier did not open for a late spectator, passed it the way the game does");
	g_barrierSeenAt = 0;
}

void FinishSetup()
{
	if (g_setupFinished || ReadGameInt(GameOffsets::RoomWatch::kSceneId) != GameOffsets::RoomWatch::kSceneBattleStart)
		return;

	g_setupFinished = true;
	LogRoomState("the game set the match up with the host's sides");

	const bool sides = ReturnToSpectatorSides();
	const bool stage = WriteGameInt(GameOffsets::RoomWatch::kBgPendingNumber, g_safeStage);
	const bool bgm = WriteGameInt(GameOffsets::RoomWatch::kBattleBgm, g_accepted.bgm);
	const bool seed = WriteMatchSeed(g_accepted.seed);
	KeepPlayersShown();

	LogRoomState(sides && stage && bgm && seed
		? "back to spectator sides, host stage/bgm/seed applied"
		: "the spectator sides or host stage/bgm/seed could not be written");
}

void ReleaseCustomHistoryStream()
{
	if (g_useGekkoStream || g_customStreamReleased || g_host == 0)
		return;

	g_customStreamReleased = true;
	SendTo(g_host, RoomWatchWire::Type_Leave);
	SpectatorStore::SetFeedOnly(false);
	SpectatorStore::Hold(false);
	SpectatorStore::SetActive(false);
	NetLog::Write("room watch viewer: custom spectator session active, released mod-channel history stream");
}

void Arrive(DWORD now)
{
	if (g_host != 0 && !g_hostLeftDuringEnter && NetLink::Lobby() != 0 && !IsInCurrentLobby(g_host))
	{
		NetLog::Write("room watch viewer: host %llu left the Steam lobby while entering",
			static_cast<unsigned long long>(g_host));
		OnHostLeft(g_host);
		if (g_state == State::Idle)
			return;
	}

	const NetLink::Snapshot& link = NetLink::Current();

	FinishSetup();
	PassBarrier(now);
	AskToBeAdded(now);
	SendAck(now);

	const bool isCustomSpectator = link.backend == NetLink::Backend_Custom && link.customSpectator;
	const bool isSpectatorSession = link.backend == NetLink::Backend_Spectator || isCustomSpectator;

	if (isSpectatorSession)
		g_sessionSeen = true;

	if (g_hostLeftDuringEnter && !isSpectatorSession &&
		ReadGameInt(GameOffsets::RoomWatch::kSceneId) == GameOffsets::RoomWatch::kSceneNetwork &&
		(g_sessionSeen || g_setupFinished))
	{
		LogRoomState("returned to the room after the host's match ended while entering");
		Stop("the match ended");
		return;
	}

	if (isSpectatorSession && !link.synchronizing && (g_endpointAdded || isCustomSpectator || g_hostLeftDuringEnter))
	{
		if (isCustomSpectator)
			ReleaseCustomHistoryStream();

		Become(State::Watching, g_hostLeftDuringEnter ? "closing ended match" : "watching the match in progress");
		return;
	}

	if (now - g_enteredAt >= kEnterTimeoutMs)
	{
		LogRoomState("gave up entering");
		Stop("the match did not start here in time");
	}
}

// Log of 2026-12-24 20:11: the host's "match over" arrives after the session here is gone, too late to tell the two apart.
void NoteHowTheWatchEnds()
{
	if (ReadGameInt(GameOffsets::RoomWatch::kSceneId) == GameOffsets::RoomWatch::kSceneWinDemo)
		g_nextMatch.OnMatchOver();

	if (ReadGameInt(GameOffsets::RoomWatch::kNetworkCloseReason) == GameOffsets::RoomWatch::kNetworkCloseReasonSpectatorLeft)
		g_nextMatch.OnUserLeft();
}

void Follow(DWORD now)
{
	if (g_host != 0 && NetLink::Lobby() != 0 && !IsInCurrentLobby(g_host))
	{
		g_nextMatch.OnMatchOver();
		SpectatorStore::MarkHostEnded();
	}

	const NetLink::Snapshot& link = NetLink::Current();

	SendAck(now);

	const bool isCustomSpectator = link.backend == NetLink::Backend_Custom && link.customSpectator;
	const bool isSpectatorSession = link.backend == NetLink::Backend_Spectator || isCustomSpectator;

	if (isSpectatorSession)
	{
		if (isCustomSpectator)
			ReleaseCustomHistoryStream();

		NoteHowTheWatchEnds();
		KeepPlayersShown();
		g_sessionSeen = true;
		return;
	}

	if (!g_sessionSeen)
		return;

	LogRoomState("the spectator session ended");
	g_nextMatch.OnWatchEnded(now);
	Stop("the match ended");
}

void WriteRoomTask(int task, const char* when)
{
	WriteGameInt(GameOffsets::RoomWatch::kRoomTaskState, task);
	LogRoomState(when);
}

void TakePostMatchStep(PostMatchBarrierRule::Step step)
{
	switch (step)
	{
	case PostMatchBarrierRule::Step::PassBarrier1:
		if (RunRoomStep(GameOffsets::RoomWatch::kFnRoomPostBattleReset))
		{
			WriteRoomTask(GameOffsets::RoomWatch::kRoomTaskPostMatchBarrier2,
				"post-match barrier 1 did not open for a spectator, passed it the way the game does");
		}
		return;
	case PostMatchBarrierRule::Step::PassBarrier2:
		WriteRoomTask(GameOffsets::RoomWatch::kRoomTaskPostMatchCleanup,
			"post-match barrier 2 did not open for a spectator, passed it the way the game does");
		return;
	case PostMatchBarrierRule::Step::LeaveCleanup:
		WriteRoomTask(GameOffsets::RoomWatch::kRoomTaskPostMatchBarrier3,
			"the players are already in another match, left the post-match cleanup");
		return;
	case PostMatchBarrierRule::Step::ReloadRoomScreen:
		WriteRoomTask(GameOffsets::RoomWatch::kRoomTaskReloadScreen,
			"post-match barrier 3 did not open for a spectator, reloading the full room screen");
		return;
	case PostMatchBarrierRule::Step::EnterIdle:
		if (RunRoomStep(GameOffsets::RoomWatch::kFnRoomEnterIdle))
			LogRoomState("post-match barrier 3 did not open for a spectator, entered room idle the way the game does");
		return;
	default:
		return;
	}
}

// Participating spectators and the room owner must never skip room-wide barriers 1-3: the owner's
// FUN_006627f0 requires exact barrier equality, so skipping deadlocks the room until the 60s 0xfffffc25 drop.
void PassPostMatchBarrier(DWORD now)
{
	if (NetLink::Lobby() == 0 || !ModPresence::InRoom() ||
		NetLink::Current().backend != NetLink::Backend_None ||
		!PostMatchBarrierRule::MaySkip(IsRoomOwner(), IsSeated(), OwnerWaitsForThisMachine()))
	{
		g_postMatchBarrier.Disarm();
		return;
	}

	if (ReadGameInt(GameOffsets::RoomWatch::kSceneId) != GameOffsets::RoomWatch::kSceneNetwork)
	{
		g_postMatchBarrier.Reset();
		return;
	}

	const int task = ReadGameInt(GameOffsets::RoomWatch::kRoomTaskState);
	const bool lightScreen = ReadGameInt(GameOffsets::RoomWatch::kNetworkRoomScreenLight) == 1;

	TakePostMatchStep(g_postMatchBarrier.Update(task, lightScreen, RoomWatchViewer::MatchOnOffer(),
		OwnerWaitsForThisMachine(), now));
}

void MaybeJoinNextMatch(DWORD now)
{
	if (!g_nextMatch.MayJoin(now))
		return;

	if (NetLink::Lobby() == 0 || !ModPresence::InRoom() ||
		NetLink::Current().backend != NetLink::Backend_None || IsSeated())
	{
		g_nextMatch.Cancel();
		return;
	}

	if (EntryBlocker() != nullptr || !RoomWatchViewer::MatchOnOffer())
		return;

	g_nextMatch.Cancel();
	NetLog::Write("room watch viewer: another match is already running in this room, joining it");
	g_skipVersusScreen = RoomWatchViewer::WatchInProgress();
}

}

void RoomWatchViewer::Update()
{
	const DWORD now = GetTickCount();

	switch (g_state)
	{
	case State::Idle:
		PassPostMatchBarrier(now);
		MaybeJoinNextMatch(now);
		return;
	case State::Asking:
		Ask(now);
		return;
	case State::Entering:
		Arrive(now);
		return;
	case State::Watching:
		Follow(now);
		return;
	default:
		return;
	}
}

void RoomWatchViewer::Receive(uint8_t type, const uint8_t* data, int size, uint64_t from)
{
	switch (type)
	{
	case RoomWatchWire::Type_Accepted:
		OnAccepted(from, data, size);
		return;
	case RoomWatchWire::Type_Added:
		OnAdded(from, data, size);
		return;
	case RoomWatchWire::Type_History:
		OnHistory(from, data, size);
		return;
	case RoomWatchWire::Type_Leave:
		g_offers.Forget(from);
		OnHostLeft(from);
		return;
	case RoomWatchWire::Type_Available:
		if (IsInCurrentLobby(from))
			g_offers.Note(from, GetTickCount());
		return;
	default:
		return;
	}
}

bool RoomWatchViewer::MatchOnOffer()
{
	return g_offers.AnyFresh(GetTickCount());
}

bool RoomWatchViewer::WatchInProgress()
{
	if (g_state != State::Idle)
		return false;

	if (NetLink::Lobby() == 0 || !ModPresence::InRoom())
	{
		strncpy_s(g_status, "you are not in a room", _TRUNCATE);
		return false;
	}

	if (NetLink::Current().backend != NetLink::Backend_None)
	{
		strncpy_s(g_status, "you are already in a match", _TRUNCATE);
		return false;
	}

	std::vector<uint64_t> candidates = RoomMembersWithMod();

	if (candidates.empty())
	{
		strncpy_s(g_status, "nobody else in this room runs the mod", _TRUNCATE);
		return false;
	}

	if (!SpectatorStore::SetActive(true))
	{
		strncpy_s(g_status, "watching is not supported on this game version", _TRUNCATE);
		return false;
	}

	SpectatorStore::Reset();
	SpectatorStore::Hold(true);
	g_skipVersusScreen = false;
	g_candidates.swap(candidates);
	g_host = 0;
	g_asks = 0;
	g_askedAt = 0;
	g_ackedAt = 0;

	LogRoomState("asked to watch");
	Become(State::Asking, "asking the first player");
	return true;
}

void RoomWatchViewer::Leave()
{
	g_nextMatch.Cancel();
	g_postMatchBarrier.Disarm();

	if (g_state == State::Idle)
		return;

	Stop("not watching");
}

bool RoomWatchViewer::IsBusy()
{
	return g_state != State::Idle;
}

const char* RoomWatchViewer::StatusText()
{
	return g_status;
}
