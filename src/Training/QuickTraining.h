#pragma once

namespace QuickTraining
{
	bool Install();
	bool IsAvailable();

	bool LaunchFromMainMenu();
	bool CanLaunchNow();

	const char* StatusText();
}
