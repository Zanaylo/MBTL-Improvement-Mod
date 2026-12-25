#pragma once

#include "Training/Dummy/InputFrame.h"

#include <cstdint>

namespace PlayerControl
{
	using Input = InputFrame;

	constexpr int kMaxScript = 2400;

	bool Initialize();
	bool IsAvailable();

	int GetDummySide();

	void RunScript(int player, const Input* frames, int count);
	void StopScript(int player);
	bool IsScriptRunning(int player);

	using LeverFilter = int (*)(int player, int lever);
	void SetLeverFilter(LeverFilter filter);

	void Update();
	void OnFrameUpdate();
}
