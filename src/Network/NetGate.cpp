#include "Network/NetGate.h"

namespace {

NetGate::PeerVerifier g_verifier = nullptr;

uint64_t g_budgetPeer = 0;
uint32_t g_budgetMatch = 0;
volatile LONG g_peerBytes = 0;
DWORD g_lastPeerSend = 0;
DWORD g_lastDirectSend = 0;
DWORD g_directWindowStart = 0;
int g_directWindowBytes = 0;

void Rebudget(uint64_t peer, uint32_t match)
{
	if (peer == g_budgetPeer && match == g_budgetMatch)
		return;

	g_budgetPeer = peer;
	g_budgetMatch = match;
	InterlockedExchange(&g_peerBytes, 0);
	g_lastPeerSend = 0;
}

NetGate::Verdict Hold(const char*& why, const char* reason)
{
	why = reason;
	return NetGate::Verdict_Hold;
}

NetGate::Verdict Drop(const char*& why, const char* reason)
{
	why = reason;
	return NetGate::Verdict_Drop;
}

bool LinkBusy(const NetLink::Snapshot& snapshot)
{
	return snapshot.hasPeer && NetGate::IsLinkBusy(snapshot.peer.pending, snapshot.peer.ping);
}

NetGate::Verdict JudgePeer(const NetGate::Request& request, const NetLink::Snapshot& snapshot, DWORD now,
	const char*& why)
{
	if (!snapshot.hasPeer)
		return Hold(why, "no match is connected");

	if (snapshot.peer.id != request.to)
		return Drop(why, "the opponent changed");

	Rebudget(snapshot.peer.id, snapshot.match);

	if (!request.probe && !NetGate::IsVerified(request.to))
		return Drop(why, "the opponent is not known to run the mod, so nothing is sent to them");

	if (snapshot.ggpoRead && (snapshot.synchronizing || snapshot.peer.state != NetLink::State_Running))
		return Hold(why, "the match connection is still starting");

	if (!snapshot.ggpoRead && snapshot.peer.state == NetLink::State_Disconnected)
		return Hold(why, "the connection to the opponent failed");

	if (LinkBusy(snapshot))
		return Hold(why, "the connection is busy");

	if (g_peerBytes + request.size > NetGate::kPeerBudgetBytes)
		return Drop(why, "the per match budget is spent");

	if (g_lastPeerSend != 0 && now - g_lastPeerSend < NetGate::kPeerSpacingMs)
		return Hold(why, "spacing");

	return NetGate::Verdict_Send;
}

NetGate::Verdict JudgeDirect(const NetGate::Request& request, const NetLink::Snapshot& snapshot, DWORD now,
	const char*& why)
{
	if (LinkBusy(snapshot))
		return Hold(why, "the connection is busy");

	if (now - g_directWindowStart >= 1000)
	{
		g_directWindowStart = now;
		g_directWindowBytes = 0;
	}

	if (g_directWindowBytes + request.size > NetGate::kDirectBytesPerSecond)
		return Hold(why, "spacing");

	if (g_lastDirectSend != 0 && now - g_lastDirectSend < NetGate::kDirectSpacingMs)
		return Hold(why, "spacing");

	return NetGate::Verdict_Send;
}

}

void NetGate::SetPeerVerifier(PeerVerifier verifier)
{
	g_verifier = verifier;
}

bool NetGate::IsVerified(uint64_t id)
{
	return g_verifier != nullptr && g_verifier(id);
}

// GGPO keeps about a round trip of inputs unacknowledged, so a fixed limit of 8 held every send above ~130 ms,
// spectators included (measured on UNI2 at 266 ms: 16-17 pending for the whole match).
bool NetGate::IsLinkBusy(int pendingFrames, int pingMs)
{
	const int framesInFlight = pingMs > 0 ? (pingMs * 1000 + kFrameMicros - 1) / kFrameMicros : 0;
	return pendingFrames > framesInFlight + kBusyPendingFrames;
}

NetGate::Verdict NetGate::Judge(const Request& request, const NetLink::Snapshot& snapshot, DWORD now, const char*& why)
{
	why = "";

	if (request.to == 0)
		return Drop(why, "no recipient");

	if (now - request.queuedAt > request.ttlMs)
		return Drop(why, "it waited too long");

	if (request.toPeer || (snapshot.hasPeer && request.to == snapshot.peer.id))
		return JudgePeer(request, snapshot, now, why);

	return JudgeDirect(request, snapshot, now, why);
}

void NetGate::NoteSent(const Request& request, DWORD now)
{
	if (request.toPeer || request.to == g_budgetPeer)
	{
		g_lastPeerSend = now;
		InterlockedExchangeAdd(&g_peerBytes, request.size);
		return;
	}

	g_lastDirectSend = now;
	g_directWindowBytes += request.size;
}

bool NetGate::MayTouchRoom(const NetLink::Snapshot& snapshot)
{
	return !NetLink::InSession(snapshot);
}

bool NetGate::MayTouchRoom()
{
	return !NetLink::InSession();
}

int NetGate::PeerBytesThisSession()
{
	return static_cast<int>(g_peerBytes);
}
