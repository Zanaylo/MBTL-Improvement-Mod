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
		std::string error;
		bool enabled = true;
		bool loaded = false;
	};

	std::string Root();

	void Initialize();
	void Shutdown();

	const std::vector<Record>& All();
	int LoadedCount();

	void SetEnabled(size_t index, bool enabled);
	bool NeedsRestart();
}
