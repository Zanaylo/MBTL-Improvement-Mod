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

// Log of 2026-12-24: after a match the room goes battle, leaving-battle (0x17), then barrier 1, so 0x17 is not the end.
bool IsPostMatchClearedTask(int task)
{
	return task == Room::kRoomTaskIdle ||
		task == Room::kRoomTaskWaitingForMatch;
}

}

PostMatchBarrierRule::PostMatchBarrierRule(uint32_t graceMs, uint32_t graceWithPlayersInRoomMs)
	: m_graceMs(graceMs), m_graceWithPlayersInRoomMs(graceWithPlayersInRoomMs)
{
}

bool PostMatchBarrierRule::MaySkip(bool isRoomOwner, bool isSeated, bool ownerWaitsForThisMachine)
{
	if (isRoomOwner)
		return false;

	return !isSeated || !ownerWaitsForThisMachine;
}

void PostMatchBarrierRule::Arm()
{
	Reset();
	m_armed = true;
	m_reloadedScreen = false;
}

void PostMatchBarrierRule::Disarm()
{
	Reset();
	m_armed = false;
}

bool PostMatchBarrierRule::IsArmed() const
{
	return m_armed;
}

PostMatchBarrierRule::Step PostMatchBarrierRule::Update(int task, bool roomScreenIsLight,
	bool anotherMatchIsRunning, bool ownerWaitsForThisMachine, uint32_t now)
{
	if (!m_armed)
	{
		Reset();
		return Step::None;
	}

	const Step step = StepFor(task, roomScreenIsLight && !m_reloadedScreen);

	if (step == Step::None)
	{
		if (IsPostMatchClearedTask(task))
			Disarm();
		else
			Reset();
		return Step::None;
	}

	if (task != m_task)
	{
		m_task = task;
		m_seenAt = now;
		return Step::None;
	}

	const bool barrierMayOpen = ownerWaitsForThisMachine && !anotherMatchIsRunning;
	const uint32_t grace = barrierMayOpen ? m_graceWithPlayersInRoomMs : m_graceMs;

	if (!m_steppedIn && now - m_seenAt < grace)
		return Step::None;

	m_steppedIn = true;

	if (step == Step::ReloadRoomScreen)
		m_reloadedScreen = true;

	if (step == Step::EnterIdle)
		Disarm();

	return step;
}

void PostMatchBarrierRule::Reset()
{
	m_task = 0;
	m_seenAt = 0;
	m_steppedIn = false;
}
