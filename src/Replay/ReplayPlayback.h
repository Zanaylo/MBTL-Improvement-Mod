#pragma once

namespace ReplayPlayback
{
	bool IsPlaying();
	bool IsInIntro();
	bool IsPaused();

	int SeekFrame();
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
