#pragma once

enum class ReplayCommand
{
	None,
	Hold,
	Rewind,
	Skip,
	StepFrame,
	ToggleSlow,
	ToggleFast,
};

struct ReplayButtons
{
	int lever = 0;
	bool confirm = false;
	bool cancel = false;
	bool cancelDown = false;
	bool slow = false;
	bool fast = false;
	bool previousRound = false;
	bool nextRound = false;

	bool BelongToGame() const { return confirm || previousRound || nextRound; }
};

class ReplayControls
{
public:
	static constexpr int kLeverLeft = 4;
	static constexpr int kLeverRight = 6;
	static constexpr int kRepeatAfter = 20;
	static constexpr int kRepeatEvery = 3;

	ReplayCommand Choose(const ReplayButtons& buttons, bool holding);

private:
	bool CancelRepeats(bool down);

	int m_cancelFrames = 0;
};
