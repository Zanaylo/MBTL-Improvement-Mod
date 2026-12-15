#pragma once

#include "Addons/AddonSettings.h"

#include <string>
#include <vector>

struct AddonManifest
{
	std::string id;
	std::string name;
	std::string version;
	std::string author;
	std::string description;
	std::string nativeDll;
	std::string url;
	std::vector<std::string> games;
	std::vector<AddonSetting> settings;

	static AddonManifest Parse(const std::string& text, const std::string& fallbackId);
	bool IsNative() const { return !nativeDll.empty(); }
	bool Supports(const std::string& game) const;
};
