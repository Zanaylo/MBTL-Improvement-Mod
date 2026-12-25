#include "Palette/SearchChibis.h"

#include "Game/Menus/SearchChibiMap.h"
#include "Hooks/HookManager.h"
#include "Palette/PlayerChibi.h"

namespace {

using RowDrawFn = void(__thiscall*)(void* screen, int room, const uint8_t* entry);
using PanelDrawFn = void(__thiscall*)(void* panel, int chara, const uint8_t* look, int unused);

PlayerChibi::Seat g_rows[SearchChibiMap::kRows] = {};
PlayerChibi::Seat g_panel = {};
RowDrawFn g_rowDraw = nullptr;
PanelDrawFn g_panelDraw = nullptr;

void __fastcall HookedRowDraw(void* screen, void*, int room, const uint8_t* entry)
{
	g_rowDraw(screen, room, entry);

	SearchChibiMap::Owner owner = {};
	int slot = 0;

	if (SearchChibiMap::ReadRow(reinterpret_cast<uintptr_t>(screen), room, reinterpret_cast<uintptr_t>(entry), slot, owner))
		PlayerChibi::Paint(g_rows[slot], owner.look, owner.steamId);
}

void __fastcall HookedPanelDraw(void* panel, void*, int chara, const uint8_t* look, int unused)
{
	g_panelDraw(panel, chara, look, unused);

	SearchChibiMap::Owner owner = {};

	if (SearchChibiMap::ReadPanel(reinterpret_cast<uintptr_t>(panel), reinterpret_cast<uintptr_t>(look), owner))
		PlayerChibi::Paint(g_panel, owner.look, owner.steamId);
}

}

void SearchChibis::Install()
{
	SearchChibiMap::Initialize();

	if (SearchChibiMap::RowDraw() != 0)
	{
		HookManager::CreateAndEnableHook(reinterpret_cast<void*>(SearchChibiMap::RowDraw()),
			reinterpret_cast<void*>(&HookedRowDraw), reinterpret_cast<void**>(&g_rowDraw), "RoomSearchRow");
	}

	if (SearchChibiMap::PanelDraw() != 0)
	{
		HookManager::CreateAndEnableHook(reinterpret_cast<void*>(SearchChibiMap::PanelDraw()),
			reinterpret_cast<void*>(&HookedPanelDraw), reinterpret_cast<void**>(&g_panelDraw), "RoomSearchPanel");
	}
}
