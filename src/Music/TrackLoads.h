#pragma once

struct TrackRequest
{
	static constexpr int kPathBytes = 260;

	char path[kPathBytes];
	int loops;
	double loopStart;
};

class TrackLoads
{
public:
	void* Submit(const TrackRequest& request);
	void* Cancel();

	bool Take(TrackRequest& outRequest, unsigned& outTicket);
	bool Complete(unsigned ticket, void* track);
	void* Collect();

	bool IsLoading() const;

private:
	static constexpr unsigned kNoTicket = 0;

	TrackRequest m_request = {};
	unsigned m_lastTicket = kNoTicket;
	unsigned m_wanted = kNoTicket;
	void* m_ready = nullptr;
	bool m_waiting = false;
};
