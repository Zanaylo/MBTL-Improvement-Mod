#pragma once

#include "Training/TickListener.h"

#include <cstdint>

namespace FrameStepper
{
	enum class FreezeMode
	{
		TickSuppress,
		StopTime
	};

	bool Initialize();
	void AddTickListener(ITickListener* listener);
	bool IsImplemented();
	const char* StatusText();

	bool IsPaused();
	bool IsFrozen();
	void SetPaused(bool paused);
	void TogglePaused();
	void RequestStep(int frames);
	void RequestRepaint();

	FreezeMode GetMode();
	void SetMode(FreezeMode mode);
	FreezeMode GetEffectiveMode();
	bool IsModeForced();
	bool IsModeSupported(FreezeMode mode);
	const char* GetModeName(FreezeMode mode);

	int GetStepSize();
	void SetStepSize(int frames);

	int GetResumeCountdown();
	void SetManualResumeDelay(int frames);
	void SetPausedAutomatically(int resumeDelayFrames);
	void FreezeFor(int frames, FreezeMode mode);

	bool ConsumeSteppedFlag();
	bool NeedsFrozenFrameReplay();

	uint64_t CallCount();
	uint64_t SuppressedCount();
}
