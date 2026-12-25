#include "Training/RapidBeat/RapidBeatChoice.h"

void RapidBeatChoice::Choose(int side, int type)
{
	m_wanted[side].store(type, std::memory_order_release);
}

void RapidBeatChoice::Drop(int side)
{
	Choose(side, kNone);
}

void RapidBeatChoice::NoteLive(int side, int type)
{
	m_live[side].store(type, std::memory_order_release);
}

void RapidBeatChoice::OnFrame(bool matchOver)
{
	if (!matchOver)
		return;

	for (int side = 0; side < Players::kTeams; ++side)
		Drop(side);
}

int RapidBeatChoice::Wanted(int side) const
{
	return m_wanted[side].load(std::memory_order_acquire);
}

int RapidBeatChoice::Shown(int side) const
{
	const int wanted = Wanted(side);
	return wanted != kNone ? wanted : m_live[side].load(std::memory_order_acquire);
}
