#pragma once

#include <string>

namespace ConfigFiles
{
	enum class Outcome
	{
		Ready,
		Fresh,
		Migrated,
		Merged,
		Failed,
	};

	struct Result
	{
		Outcome kind;
		int files;
		std::string backup;
	};

	Result PrepareIn(const std::string& root, const std::string& legacyPath, const std::string& defaults);
}
