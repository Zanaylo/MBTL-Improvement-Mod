#include "Music/TrackLoads.h"

void* TrackLoads::Submit(const TrackRequest& request)
{
	void* const replaced = Cancel();

	if (++m_lastTicket == kNoTicket)
		++m_lastTicket;

	m_request = request;
	m_wanted = m_lastTicket;
	m_waiting = true;
	return replaced;
}

void* TrackLoads::Cancel()
{
	m_wanted = kNoTicket;
	m_waiting = false;
	return Collect();
}

bool TrackLoads::Take(TrackRequest& outRequest, unsigned& outTicket)
{
	if (!m_waiting)
		return false;

	m_waiting = false;
	outRequest = m_request;
	outTicket = m_wanted;
	return true;
}

bool TrackLoads::Complete(unsigned ticket, void* track)
{
	if (ticket == kNoTicket || ticket != m_wanted)
		return false;

	m_wanted = kNoTicket;
	m_ready = track;
	return true;
}

void* TrackLoads::Collect()
{
	void* const track = m_ready;
	m_ready = nullptr;
	return track;
}

bool TrackLoads::IsLoading() const
{
	return m_wanted != kNoTicket;
}
