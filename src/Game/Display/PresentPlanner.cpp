#include "Game/Display/PresentPlanner.h"

#include <cmath>

namespace {

constexpr int64_t kHalf = 2;

int64_t FloorDivide(int64_t value, int64_t divisor)
{
	const int64_t quotient = value / divisor;
	return (value % divisor != 0 && (value < 0) != (divisor < 0)) ? quotient - 1 : quotient;
}

}

PresentPlanner::PresentPlanner(double maxRateMismatch)
	: m_maxRateMismatch(maxRateMismatch)
{
}

// Next rounds to the nearest slot. The input delay bias starts a skipped frame up to 8 ms after its slot, so a whole frame
// from there rounds two slots ahead and gives back the frame the skip had gained (measured: 0 gained out of 1 and 2).
int64_t PresentPlanner::DeadlineAfterSkip(int64_t windowStartTicks, int64_t refreshTicks)
{
	return windowStartTicks + (refreshTicks + 1) / kHalf;
}

void PresentPlanner::SetLeadTicks(int64_t leadTicks)
{
	m_leadTicks = leadTicks;
}

void PresentPlanner::SetPhaseOffsetTicks(int64_t phaseOffsetTicks)
{
	m_phaseOffsetTicks = phaseOffsetTicks;
}

PresentPlanner::Plan PresentPlanner::Next(int64_t nowTicks, int64_t deadlineTicks, int64_t framePeriodTicks,
	const DisplayGrid& grid) const
{
	if (grid.refreshTicks <= 0 || framePeriodTicks <= 0)
		return { Verdict::NoClock, deadlineTicks, 0 };

	const int refreshes = RefreshesPerFrame(framePeriodTicks, grid.refreshTicks);
	if (refreshes == 0)
		return { Verdict::RateMismatch, deadlineTicks, 0 };

	const int64_t slot = NearestSlot(deadlineTicks, grid, refreshes);
	if (slot < nowTicks)
		return { Verdict::Late, nowTicks, refreshes };

	return { Verdict::OnSlot, slot, refreshes };
}

int PresentPlanner::RefreshesPerFrame(int64_t framePeriodTicks, int64_t refreshTicks) const
{
	const int64_t refreshes = (framePeriodTicks + refreshTicks / kHalf) / refreshTicks;
	if (refreshes < 1)
		return 0;

	const double mismatch = std::fabs(static_cast<double>(framePeriodTicks - refreshes * refreshTicks)) /
		static_cast<double>(framePeriodTicks);

	return mismatch <= m_maxRateMismatch ? static_cast<int>(refreshes) : 0;
}

int64_t PresentPlanner::NearestSlot(int64_t deadlineTicks, const DisplayGrid& grid, int refreshes) const
{
	const int64_t phaseShift = refreshes >= 2 ? m_phaseOffsetTicks : 0;
	const int64_t firstSlot = grid.anchorTicks - m_leadTicks + phaseShift;
	const int64_t slotRefreshes = FloorDivide(deadlineTicks - firstSlot + grid.refreshTicks / kHalf, grid.refreshTicks);
	return firstSlot + slotRefreshes * grid.refreshTicks;
}
