#include "Network/HostPalettes.h"

#include "Network/HostPaletteText.h"
#include "Network/NetLog.h"
#include "Network/SteamInterfaces.h"

#include <atomic>
#include <vector>

namespace {

constexpr const char* kLobbyKey = "mbtlim_host_pal";
constexpr DWORD kCheckMs = 2000;

struct Host
{
	uint64_t owner;
	std::string outfit;

	bool operator==(const Host& other) const { return owner == other.owner && outfit == other.outfit; }
};

SRWLOCK g_lock = SRWLOCK_INIT;
std::vector<Host> g_hosts;
std::atomic<unsigned> g_revision{ 0 };
std::atomic<uint64_t> g_room{ 0 };

std::string g_published;
uint64_t g_publishedIn = 0;
DWORD g_lastCheck = 0;

bool OwnsLobby(uint64_t lobby, uint64_t self)
{
	return self != 0 && SteamInterfaces::GetLobbyOwner(lobby) == self;
}

}

void HostPalettes::NoteRoom(uint64_t lobby)
{
	g_room.store(lobby);
}

void HostPalettes::Publish(uint64_t lobby, const std::string& outfit, DWORD now)
{
	if (lobby != g_publishedIn)
	{
		g_publishedIn = lobby;
		g_published.clear();
		g_lastCheck = 0;
	}

	if (lobby == 0 || lobby != g_room.load() || (g_lastCheck != 0 && now - g_lastCheck < kCheckMs))
		return;

	g_lastCheck = now;
	const uint64_t self = SteamInterfaces::GetOwnSteamId();

	if (!OwnsLobby(lobby, self))
	{
		g_published.clear();
		return;
	}

	const std::string text = HostPaletteText::Make(self, outfit);

	if (text == g_published || !SteamInterfaces::SetLobbyData(lobby, kLobbyKey, text.c_str()))
		return;

	g_published = text;
	NetLog::Write("host palette: published %u characters for the room search", static_cast<unsigned>(text.size()));
}

void HostPalettes::Collect(const uint64_t* lobbies, int count)
{
	std::vector<Host> found;

	for (int i = 0; i < count; ++i)
	{
		const char* const text = SteamInterfaces::GetLobbyData(lobbies[i], kLobbyKey);
		Host host = {};

		if (text != nullptr && HostPaletteText::Parse(text, host.owner, host.outfit))
			found.push_back(host);
	}

	NetLog::Write("host palette: %u of %d room(s) found share one", static_cast<unsigned>(found.size()), count);

	AcquireSRWLockExclusive(&g_lock);
	const bool changed = !(found == g_hosts);

	if (changed)
		g_hosts.swap(found);

	ReleaseSRWLockExclusive(&g_lock);

	if (changed)
		++g_revision;
}

unsigned HostPalettes::Revision()
{
	return g_revision.load();
}

bool HostPalettes::Find(uint64_t owner, RoomPaletteCodec::Outfit& out)
{
	std::string outfit;

	AcquireSRWLockShared(&g_lock);

	for (const Host& host : g_hosts)
	{
		if (host.owner == owner)
			outfit = host.outfit;
	}

	ReleaseSRWLockShared(&g_lock);
	return RoomPaletteCodec::Decode(outfit, out);
}
