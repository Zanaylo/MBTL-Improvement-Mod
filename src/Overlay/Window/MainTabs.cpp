#include "Overlay/Window/MainTabs.h"

const char* MainTabs::Label(Tab tab)
{
	switch (tab)
	{
	case Tab_Training:
		return "Training";
	case Tab_Visuals:
		return "Visuals";
	case Tab_Audio:
		return "Audio";
	case Tab_Online:
		return "Online";
	case Tab_Mod:
		return "Mod";
	case Tab_Debug:
		return "Debug";
	case Tab_Config:
		return "Config";
	default:
		return "";
	}
}
