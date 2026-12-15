#include "Replay/TakeoverSession.h"

namespace {

int Other(int side)
{
	return side == 0 ? 1 : 0;
}

}

bool TakeoverSession::Allows(TakeoverAction action) const
{
	switch (action)
	{
	case TakeoverAction::Start:
		return !IsRunning();
	case TakeoverAction::Exit:
	case TakeoverAction::Restart:
		return IsRunning();
	case TakeoverAction::StartPlus:
		return IsRunning() && !m_plus && HasTake();
	case TakeoverAction::ExitPlus:
		return IsRunning() && m_plus;
	default:
		return false;
	}
}

bool TakeoverSession::Apply(TakeoverAction action, int side)
{
	if (!Allows(action))
		return false;

	switch (action)
	{
	case TakeoverAction::Start:
		if (side < 0 || side >= kSides)
			return false;
		m_side = side;
		m_take.Clear();
		break;
	case TakeoverAction::Exit:
		Abort();
		return true;
	case TakeoverAction::StartPlus:
		m_plus = true;
		m_side = Other(m_side);
		break;
	case TakeoverAction::ExitPlus:
		m_plus = false;
		m_side = Other(m_side);
		m_take.Clear();
		break;
	default:
		break;
	}

	EnterStandby();
	return true;
}

bool TakeoverSession::TickLeadIn()
{
	if (!IsStandby() || ++m_elapsed < kLeadInFrames)
		return false;

	m_phase = Phase::Active;

	if (m_plus)
		m_take.Rewind();
	else
		m_take.Clear();

	return true;
}

void TakeoverSession::Abort()
{
	m_phase = Phase::Idle;
	m_plus = false;
	m_elapsed = 0;
	m_take.Clear();
}

InputSource TakeoverSession::SourceOf(int side) const
{
	if (!IsActive())
		return InputSource::Replay;

	if (side == m_side)
		return InputSource::Player;

	return m_plus ? InputSource::Take : InputSource::Replay;
}

void TakeoverSession::Record(int slot, uint32_t word)
{
	if (IsActive() && !m_plus)
		m_take.Record(slot, word);
}

uint32_t TakeoverSession::NextTakeWord(int slot)
{
	return m_take.Next(slot);
}

void TakeoverSession::EnterStandby()
{
	m_phase = Phase::Standby;
	m_elapsed = 0;
}
