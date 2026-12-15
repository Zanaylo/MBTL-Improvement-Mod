#pragma once

#include <cstdint>

namespace QuickTraining
{
	bool Install();
	bool IsAvailable();

	bool LaunchFromMainMenu();
	bool CanLaunchNow();
	bool ChooseMenuAction(uint32_t action);

	const char* StatusText();
}
