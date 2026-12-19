#include "Network/RoomWatch/PostMatchBarrierRule.h"

#include "Game/GameOffsets.h"

namespace {

namespace Room = GameOffsets::RoomWatch;

PostMatchBarrierRule::Step StepFor(int task, bool roomScreenIsLight)
{
	switch (task)
	{
	case Room::kRoomTaskPostMatchBarrier1:
		return PostMatchBarrierRule::Step::PassBarrier1;
	case Room::kRoomTaskPostMatchBarrier2:
		return PostMatchBarrierRule::Step::PassBarrier2;
	case Room::kRoomTaskPostMatchCleanup:
		return PostMatchBarrierRule::Step::LeaveCleanup;
	case Room::kRoomTaskPostMatchBarrier3:
		return roomScreenIsLight ? PostMatchBarrierRule::Step::ReloadRoomScreen : PostMatchBarrierRule::Step::EnterIdle;
	default:
		return PostMatchBarrierRule::Step::None;
	}
}

}

PostMatchBarrierRule::PostMatchBarrierRule(uint32_t graceMs)
	: m_graceMs(graceMs)
{
}

PostMatchBarrierRule::Step PostMatchBarrierRule::Update(int task, bool roomScreenIsLight, uint32_t now)
{
	const Step step = StepFor(task, roomScreenIsLight);

	if (step == Step::None)
	{
		Reset();
		return Step::None;
	}

	if (task != m_task)
	{
		m_task = task;
		m_seenAt = now;
		return Step::None;
	}

	if (!m_steppedIn && now - m_seenAt < m_graceMs)
		return Step::None;

	m_steppedIn = true;
	return step;
}

void PostMatchBarrierRule::Reset()
{
	m_task = 0;
	m_seenAt = 0;
	m_steppedIn = false;
}
