#include "Core/ConfigBoot.h"

#include "Core/ConfigFiles.h"
#include "Core/ConfigLayout.h"
#include "Core/IniDocument.h"
#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/logger.h"
#include "Core/utils.h"

#include <Windows.h>

#include <cstdio>
#include <string>

namespace {

ConfigFiles::Result g_result = { ConfigFiles::Outcome::Ready, 0, std::string() };
INIT_ONCE g_prepared = INIT_ONCE_STATIC_INIT;

std::string FloatDefault(float value)
{
	char text[32] = {};
	sprintf_s(text, "%.3f", value);
	return text;
}

std::string ShippedDefaults()
{
	IniDocument document;

#define SETTING_INT(member, section, key, fallback) document.Set(section, key, std::to_string(fallback));
#define SETTING_BOOL(member, section, key, fallback) document.Set(section, key, std::to_string(fallback));
#define SETTING_FLOAT(member, section, key, fallback) document.Set(section, key, FloatDefault(fallback));
#define SETTING_STRING(member, section, key, fallback) document.Set(section, key, fallback);
#define SETTING_KEY(member, section, key, fallback) document.Set(section, key, fallback);
#define SETTING_PAD(member, section, key) document.Set(section, key, "");
#include "Core/settings.def"
#undef SETTING_INT
#undef SETTING_BOOL
#undef SETTING_FLOAT
#undef SETTING_STRING
#undef SETTING_KEY
#undef SETTING_PAD

	return document.Text();
}

BOOL CALLBACK PrepareOnce(PINIT_ONCE, PVOID, PVOID*)
{
	const std::string root = GetModRootPath() + "\\";
	const std::string legacy = Settings::IniPath();

	g_result = ConfigFiles::PrepareIn(root, legacy, ShippedDefaults());

	if (g_result.kind != ConfigFiles::Outcome::Failed)
		Ini::Route(legacy, root, &ConfigLayout::FileFor);

	return TRUE;
}

}

void ConfigBoot::Prepare()
{
	InitOnceExecuteOnce(&g_prepared, &PrepareOnce, nullptr, nullptr);
}

void ConfigBoot::LogSummary()
{
	switch (g_result.kind)
	{
	case ConfigFiles::Outcome::Ready:
		return;

	case ConfigFiles::Outcome::Fresh:
		LOG("Settings: first start, defaults were written to %d file(s) in Config and Data", g_result.files);
		return;

	case ConfigFiles::Outcome::Migrated:
		LOG("Settings: MBTL_IM.ini was split into %d file(s) in Config and Data and kept as %s",
			g_result.files, g_result.backup.c_str());
		return;

	case ConfigFiles::Outcome::Merged:
		LOG("Settings: a MBTL_IM.ini put back by hand was merged into Config and Data and kept as %s",
			g_result.backup.c_str());
		return;

	case ConfigFiles::Outcome::Failed:
		LOG("Settings: Config and Data files could not be written, MBTL_IM.ini is still used directly");
		return;
	}
}
