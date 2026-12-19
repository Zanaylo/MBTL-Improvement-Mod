#pragma once

namespace KeyboardCapture
{
	void SetTextInputActive(bool active);

	void SetKeyCaptureActive(bool active);
	void DecayKeyCapture();

	void ReleaseAll();
	void SetCameraMode(bool active);

	bool IsKeyCaptureActive();
	bool OwnsKeyboard();
}
