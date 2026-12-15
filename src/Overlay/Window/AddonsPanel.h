#pragma once

#include "Addons/AddonManager.h"

#include <string>

class AddonsPanel
{
public:
	void Draw();

private:
	struct TextEdit
	{
		std::string id;
		char text[256] = {};
	};

	void DrawTools();
	void DrawRecord(size_t index);
	void DrawSettings(const AddonManager::Record& record);
	void DrawSetting(const std::string& section, const AddonSetting& setting);
	void DrawTextField(const std::string& section, const AddonSetting& setting, const std::string& stored, bool hasStored);

	TextEdit m_edit;
};
