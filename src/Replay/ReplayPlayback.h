#pragma once

#include <cstdint>

namespace ReplayPlayback
{
	bool IsPlaying();
	bool IsInIntro();
	bool IsPaused();

	int SeekFrame();
	bool IsFrozen();
	bool IsHolding();
	bool IsSlow();

	struct Controls
	{
		int hold;
		int step;
		uint8_t stepFrame;
		uint8_t rewind;
		uint8_t slow;
	};

	Controls ReadControls();
	void WriteControls(const Controls& controls);

	void Hold();
	void Release();
	void Rewind();
	void StepFrame();
	void SetSlow(bool slow);
	void MarkMoved();
	void StopSeeking();
	void FreezeThisFrame();
	void CancelRoundCreation();

	class HiddenScope
	{
	public:
		explicit HiddenScope(bool hide);
		~HiddenScope();

		HiddenScope(const HiddenScope&) = delete;
		HiddenScope& operator=(const HiddenScope&) = delete;

	private:
		bool m_hidden = false;
		int m_mode = 0;
	};
}
