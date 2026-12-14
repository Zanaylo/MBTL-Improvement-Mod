#pragma once

#include "Training/Dummy/InputFrame.h"

#include <cstdint>

namespace PlayerControl
{
	using Input = InputFrame;

	enum Mode
	{
		Mode_Mine = 0,
		Mode_Other = 1,
		Mode_Both = 2,
	};

	constexpr int kMaxScript = 2400;

	bool Initialize();
	bool IsAvailable();

	bool ReadInput(int player, Input& out);
	int GetHomeSide();
	int GetDummySide();

	void SetMode(Mode mode);
	Mode GetMode();

	void SetHeld(uint8_t lever, uint8_t buttons);
	void Tap(uint8_t lever, uint8_t buttons);

	void RunScript(int player, const Input* frames, int count);
	void StopScript(int player);
	bool IsScriptRunning(int player);
	int GetScriptFrame(int player);

	void Release();
	bool IsDriving();

	void KeepAlive();
	void Update();
	void OnFrameUpdate();

	const char* GetStatus();
}
