#pragma once

class WindowContainer;

class TrainingPanel
{
public:
	explicit TrainingPanel(const WindowContainer& windows);

	void Draw();

private:
	void DrawHitboxControls();
	void DrawFrameMeterControls();
	void DrawHealthControls();
	void DrawProrationControls();
	void DrawHudControls();
	void DrawCharacterControls();
	void DrawEffectControls();
	void DrawCutInControls();
	void DrawFrameStepControls();
	void DrawFreezeModeCombo();
	void DrawAutoPauseControls();
	void DrawTimingControls();
	void DrawSaveStatesControls();
	void DrawLoadShortcut();
	void DrawQuickTrainingControls();
	void DrawDummyScriptControls();
	void DrawReversalControls();
	void DrawExtras();
	void DrawStageColourControls();
	void DrawHitboxTypes();
	void DrawFrameMeterOptions();
	void PersistAutoPause();

	bool DrawWindowButton(int type, const char* open, const char* close) const;

	const WindowContainer& m_windows;
};
