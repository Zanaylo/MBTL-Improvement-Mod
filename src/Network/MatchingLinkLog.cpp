#include "Network/MatchingLinkLog.h"

#include "Network/NetLog.h"

namespace {

using Sample = MatchingLinkLog::Sample;

bool g_open = false;
DWORD g_openedAt = 0;
Sample g_last = {};

bool Same(const Sample& a, const Sample& b)
{
	return a.hasPeer == b.hasPeer && a.inLobby == b.inLobby && a.ownCardIsOurs == b.ownCardIsOurs &&
		a.opponentCardHasId == b.opponentCardHasId && a.opponentPalette == b.opponentPalette && a.mod == b.mod;
}

const char* YesNo(bool value)
{
	return value ? "yes" : "no";
}

const char* ModText(ModHandshake::PeerState state)
{
	switch (state)
	{
	case ModHandshake::Peer_Waiting:
		return "waiting";
	case ModHandshake::Peer_Modded:
		return "yes";
	case ModHandshake::Peer_Unmodded:
		return "no";
	default:
		return "unknown";
	}
}

}

void MatchingLinkLog::NoteOpen(const Sample& sample, DWORD now)
{
	if (g_open && Same(sample, g_last))
		return;

	if (!g_open)
		g_openedAt = now;

	g_open = true;
	g_last = sample;
	NetLog::Write("opponent found screen: %lu ms, peer %s, mod %s, lobby %s, own card %s, opponent id %s, "
		"opponent palette %s", now - g_openedAt,
		YesNo(sample.hasPeer), ModText(sample.mod), YesNo(sample.inLobby), sample.ownCardIsOurs ? "ours" : "not ours",
		YesNo(sample.opponentCardHasId), YesNo(sample.opponentPalette));
}

void MatchingLinkLog::NoteClosed(DWORD now)
{
	if (!g_open)
		return;

	g_open = false;
	NetLog::Write("opponent found screen: closed after %lu ms", now - g_openedAt);
}
