#pragma once

#include "Core/KeyBind.h"
#include "Core/PadCombo.h"

#include <string>

struct SettingsIni
{
#define SETTING_INT(member, section, key, fallback) int member = fallback;
#define SETTING_BOOL(member, section, key, fallback) bool member = fallback;
#define SETTING_FLOAT(member, section, key, fallback) float member = fallback;
#define SETTING_STRING(member, section, key, fallback) std::string member = fallback;
#define SETTING_KEY(member, section, key, fallback) KeyBind member;
#define SETTING_PAD(member, section, key) PadCombo::Buttons member = 0;
#include "Core/settings.def"
#undef SETTING_INT
#undef SETTING_BOOL
#undef SETTING_FLOAT
#undef SETTING_STRING
#undef SETTING_KEY
#undef SETTING_PAD
};

namespace Settings
{
	void Load();
	bool IsStreamerModeFrozen();
	const std::string& IniPath();

	void SaveInt(const char* section, const char* key, int value);
	void SaveBool(const char* section, const char* key, bool value);
	void SaveFloat(const char* section, const char* key, float value);
	void SaveString(const char* section, const char* key, const char* value);
	void SaveKey(const char* section, const char* key, const KeyBind& bind);
	void SavePad(const char* section, const char* key, PadCombo::Buttons combo);

	std::string ReadSection(const char* section);
}
