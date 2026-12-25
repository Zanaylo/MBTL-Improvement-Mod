#include "Network/RoomPalettes.h"

#include "Network/HostPalettes.h"
#include "Network/LobbyWatch.h"
#include "Network/NetGate.h"
#include "Network/NetLog.h"
#include "Network/SteamInterfaces.h"

#include <windows.h>

#include <atomic>
#include <vector>

namespace {

constexpr const char* kMemberKey = "mbtlim_pal";
constexpr DWORD kRetryMs = 5000;
constexpr DWORD kScanMs = 2000;

struct Entry
{
	uint64_t id;
	std::string text;

	bool operator==(const Entry& other) const { return id == other.id && text == other.text; }
};

SRWLOCK g_lock = SRWLOCK_INIT;
std::string g_local;
std::vector<Entry> g_entries;
std::atomic<unsigned> g_revision{ 0 };

std::string g_published;
uint64_t g_lobby = 0;
long g_generation = 0;
uint64_t g_self = 0;
DWORD g_lastAttempt = 0;
DWORD g_lastScan = 0;

void Replace(std::vector<Entry>& entries)
{
	AcquireSRWLockExclusive(&g_lock);
	g_entries.swap(entries);
	ReleaseSRWLockExclusive(&g_lock);
	++g_revision;
}

void Forget(uint64_t lobby, long generation)
{
	std::vector<Entry> nobody;
	Replace(nobody);

	g_lobby = lobby;
	g_generation = generation;
	g_published.clear();
	g_lastAttempt = 0;
	g_lastScan = 0;
}

std::string Local()
{
	AcquireSRWLockShared(&g_lock);
	const std::string local = g_local;
	ReleaseSRWLockShared(&g_lock);
	return local;
}

void Publish(const std::string& local, DWORD now)
{
	if (local == g_published || (g_lastAttempt != 0 && now - g_lastAttempt < kRetryMs))
		return;

	g_lastAttempt = now;

	if (!SteamInterfaces::SetLobbyMemberData(g_lobby, kMemberKey, local.c_str()))
		return;

	g_published = local;
	NetLog::Write("room palettes: published %u characters in lobby %llu", static_cast<unsigned>(local.size()),
		static_cast<unsigned long long>(g_lobby));
}

void Scan(DWORD now)
{
	if (g_lastScan != 0 && now - g_lastScan < kScanMs)
		return;

	g_lastScan = now;

	if (g_self == 0)
		g_self = SteamInterfaces::GetOwnSteamId();

	const int count = SteamInterfaces::GetNumLobbyMembers(g_lobby);
	std::vector<Entry> found;

	for (int i = 0; i < count && i < RoomPalettes::kMaxMembers; ++i)
	{
		const uint64_t id = SteamInterfaces::GetLobbyMemberByIndex(g_lobby, i);

		if (id == 0 || id == g_self)
			continue;

		const char* const text = SteamInterfaces::GetLobbyMemberData(g_lobby, id, kMemberKey);

		if (text != nullptr && text[0] != '\0')
			found.push_back({ id, text });
	}

	if (found == g_entries)
		return;

	NetLog::Write("room palettes: %u member(s) in lobby %llu share one", static_cast<unsigned>(found.size()),
		static_cast<unsigned long long>(g_lobby));
	Replace(found);
}

}

void RoomPalettes::SetLocal(const std::string& text)
{
	AcquireSRWLockExclusive(&g_lock);
	g_local = text;
	ReleaseSRWLockExclusive(&g_lock);
}

void RoomPalettes::Tick(const NetLink::Snapshot& snapshot)
{
	const long generation = LobbyWatch::Generation();

	if (snapshot.lobby != g_lobby || generation != g_generation)
		Forget(snapshot.lobby, generation);

	if (g_lobby == 0 || !NetGate::MayTouchRoom(snapshot))
		return;

	const DWORD now = GetTickCount();

	const std::string local = Local();

	Publish(local, now);
	HostPalettes::Publish(g_lobby, local, now);
	Scan(now);
}

unsigned RoomPalettes::Revision()
{
	return g_revision.load();
}

bool RoomPalettes::Find(uint64_t member, RoomPaletteCodec::Outfit& out)
{
	std::string text;

	AcquireSRWLockShared(&g_lock);

	for (const Entry& entry : g_entries)
	{
		if (entry.id == member)
			text = entry.text;
	}

	ReleaseSRWLockShared(&g_lock);
	return RoomPaletteCodec::Decode(text, out);
}
