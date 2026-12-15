#include "Replay/ReplayControls.h"

bool ReplayControls::CancelRepeats(bool down)
{
	m_cancelFrames = down ? m_cancelFrames + 1 : 0;

	const int past = m_cancelFrames - kRepeatAfter;
	return past > 0 && past % kRepeatEvery == 0;
}

ReplayCommand ReplayControls::Choose(const ReplayButtons& buttons, bool holding)
{
	const bool repeats = CancelRepeats(buttons.cancelDown);

	if (buttons.BelongToGame())
		return ReplayCommand::None;

	if (buttons.slow)
		return ReplayCommand::ToggleSlow;

	if (buttons.fast)
		return ReplayCommand::ToggleFast;

	if (buttons.lever == kLeverLeft)
		return holding ? ReplayCommand::Rewind : ReplayCommand::Hold;

	if (buttons.cancel || repeats)
		return holding ? ReplayCommand::StepFrame : ReplayCommand::Hold;

	if (buttons.lever == kLeverRight)
		return holding ? ReplayCommand::Skip : ReplayCommand::Hold;

	return ReplayCommand::None;
}
