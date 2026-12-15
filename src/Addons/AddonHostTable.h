#pragma once

#include "Addons/AddonApi.h"
#include "Overlay/Hud/HudCanvas.h"

#include <string>
#include <vector>

namespace AddonHostTable
{
	struct MenuButton
	{
		std::string id;
		std::string label;
		std::string summary;
		void (__stdcall* onToggle)(void*) = nullptr;
		bool (__stdcall* isOpen)(void*) = nullptr;
		void* user = nullptr;
	};

	const Uni2AddonHost* Build();
	void Clear();

	void RunFrame();
	bool HasHud();
	void RunHud(const HudCanvas& canvas);

	const std::vector<MenuButton>& MenuButtons();
}
