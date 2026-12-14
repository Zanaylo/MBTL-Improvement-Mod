#pragma once

namespace MainTabs
{
	enum Tab
	{
		Tab_Training,
		Tab_Visuals,
		Tab_Audio,
		Tab_Online,
		Tab_Mod,
		Tab_Debug,
		Tab_Config,
		Tab_COUNT
	};

	const char* Label(Tab tab);
}
