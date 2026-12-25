#pragma once

#include <cstdint>

class PostMatchBarrierRule
{
public:
	enum class Step
	{
		None,
		PassBarrier1,
		PassBarrier2,
		LeaveCleanup,
		EnterIdle,
		ReloadRoomScreen
	};

	PostMatchBarrierRule(uint32_t graceMs, uint32_t graceWithPlayersInRoomMs);

	static bool MaySkip(bool isRoomOwner, bool isSeated, bool ownerWaitsForThisMachine);

	void Arm();
	void Disarm();
	bool IsArmed() const;

	Step Update(int task, bool roomScreenIsLight, bool anotherMatchIsRunning, bool ownerWaitsForThisMachine, uint32_t now);
	void Reset();

private:
	uint32_t m_graceMs;
	uint32_t m_graceWithPlayersInRoomMs;
	int m_task = 0;
	uint32_t m_seenAt = 0;
	bool m_armed = false;
	bool m_steppedIn = false;
	bool m_reloadedScreen = false;
};
