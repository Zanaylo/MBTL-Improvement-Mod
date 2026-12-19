#pragma once

#include "Addons/AddonManifest.h"

#include <string>
#include <vector>

namespace AddonManager
{
	struct Record
	{
		AddonManifest manifest;
		std::string folder;
		std::string preview;
		std::string error;
		bool enabled = true;
		bool loaded = false;
	};

	std::string Root();

	void Initialize();
	void Shutdown();

	const std::vector<Record>& All();
	const std::vector<std::string>& EnabledFolders();
	const Record* Find(const std::string& id);
	int Count();
	int LoadedCount();

	void SetEnabled(size_t index, bool enabled);
	void SetEnabled(const std::string& id, bool enabled);
	bool NeedsRestart();
}
