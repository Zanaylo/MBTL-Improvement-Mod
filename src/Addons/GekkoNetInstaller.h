#pragma once

#include <string>

namespace GekkoNetInstaller
{
	enum class State
	{
		Idle,
		Working,
		Installed,
		Failed
	};

	void Start();
	void CheckForUpdate();
	bool IsChecking();
	std::string LatestVersion();
	State Current();
	int Percent();
	std::string Error();
}
