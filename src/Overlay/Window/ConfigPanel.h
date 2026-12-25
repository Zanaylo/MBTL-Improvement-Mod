#pragma once

#include "Core/Hotkeys.h"

class ConfigPanel
{
public:
	void Draw();
	void CancelCapture();

private:
	void DrawGeneralTab();
	void DrawMenusTab();
	void DrawGameplayTab();
	void DrawUpdateOptions();
	void DrawOverlayOptions();
	void DrawMenuOptions();
	void DrawPageOrder();
	void DrawScreenShakeOptions();
	void DrawStageOptions();
	void DrawStepOptions();
	void DrawRosterOptions();
	void DrawColourSlotOptions();
	void DrawExtendedColourOptions();
	void DrawKeybindsTab();
	void DrawFunctionRow();
	void DrawBindRow(Hotkeys::Action action);
	void DrawConflicts();
	void DrawPadSection();
	void DrawPadRow(Hotkeys::Action action);
	void CapturePad();
	void Capture();
	void BeginCapture(int row);

	int m_capture = -1;
	int m_padCapture = -1;
	PadCombo::Capture m_padCombo;
};
