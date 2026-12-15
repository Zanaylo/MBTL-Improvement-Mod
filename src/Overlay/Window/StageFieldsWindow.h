#pragma once

#include "Overlay/Window/IWindow.h"
#include "Stages/StageFields.h"

#include <string>

class StageFieldsWindow : public IWindow
{
public:
	StageFieldsWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags = 0);

	void Show(int stage, const std::string& name);

protected:
	void BeforeDraw() override;
	void Draw() override;

private:
	void DrawGroupHeader(const char* group);
	void DrawField(int index);
	void DrawChoice(int index, StageFields::Value& value);
	void DrawResetAll();

	bool Edited(const char* group) const;
	void Reset(const char* group);

	int m_stage = -1;
	bool m_focus = false;
};
