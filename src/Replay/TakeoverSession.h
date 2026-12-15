#pragma once

#include "Replay/InputTake.h"

#include <cstdint>

enum class TakeoverAction
{
	None,
	Start,
	Exit,
	Restart,
	StartPlus,
	ExitPlus,
};

enum class InputSource
{
	Replay,
	Player,
	Take,
};

class TakeoverSession
{
public:
	static constexpr int kSides = 2;
	static constexpr int kLeadInFrames = 60;

	bool Allows(TakeoverAction action) const;
	bool Apply(TakeoverAction action, int side = 0);
	bool TickLeadIn();
	void Abort();

	bool IsRunning() const { return m_phase != Phase::Idle; }
	bool IsStandby() const { return m_phase == Phase::Standby; }
	bool IsActive() const { return m_phase == Phase::Active; }
	bool IsPlus() const { return m_plus; }
	bool HasTake() const { return !m_take.IsEmpty(); }
	int ControlledSide() const { return m_side; }
	int LeadInLeft() const { return IsStandby() ? kLeadInFrames - m_elapsed : 0; }

	InputSource SourceOf(int side) const;
	void Record(int slot, uint32_t word);
	uint32_t NextTakeWord(int slot);

private:
	enum class Phase
	{
		Idle,
		Standby,
		Active,
	};

	void EnterStandby();

	InputTake m_take;
	Phase m_phase = Phase::Idle;
	bool m_plus = false;
	int m_side = 0;
	int m_elapsed = 0;
};
