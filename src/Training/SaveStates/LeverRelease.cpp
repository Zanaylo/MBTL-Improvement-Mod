#include "Training/SaveStates/LeverRelease.h"

namespace {

constexpr int kNeutral = 0;
constexpr int kLeverRow = 3;
constexpr int kUpRow = 2;
constexpr int kMiddleColumn = 1;

int Row(int lever)
{
	return (lever - 1) / kLeverRow;
}

bool IsSideways(int lever)
{
	return (lever - 1) % kLeverRow != kMiddleColumn;
}

bool MovesAlike(int a, int b)
{
	if (a == kNeutral || b == kNeutral || Row(a) != Row(b))
		return false;

	return Row(a) == kUpRow || IsSideways(a) == IsSideways(b);
}

}

void LeverRelease::Arm(int direction)
{
	m_direction = direction;
	m_frames = 0;
	m_lastFrame = 0;
}

bool LeverRelease::IsArmed() const
{
	return m_direction != kNeutral;
}

int LeverRelease::Filter(int lever, int held, uint32_t frame)
{
	if (!IsArmed())
		return lever;

	if (m_frames == 0 || frame != m_lastFrame)
	{
		++m_frames;
		m_lastFrame = frame;
	}

	if (MovesAlike(lever, m_direction))
		return kNeutral;

	// The input delay can hold the direction back for this many frames, after the lever is already released.
	if (m_frames > kLeastFrames && !MovesAlike(held, m_direction))
		m_direction = kNeutral;

	return lever;
}
