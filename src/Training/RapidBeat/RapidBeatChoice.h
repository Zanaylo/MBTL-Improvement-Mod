#pragma once

#include "Training/Players.h"

#include <atomic>

class RapidBeatChoice
{
public:
	static constexpr int kNone = -1;

	void Choose(int side, int type);
	void Drop(int side);
	void NoteLive(int side, int type);
	void OnFrame(bool matchOver);

	int Wanted(int side) const;
	int Shown(int side) const;

private:
	std::atomic<int> m_wanted[Players::kTeams] = { { kNone }, { kNone } };
	std::atomic<int> m_live[Players::kTeams] = {};
};
