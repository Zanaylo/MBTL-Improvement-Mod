#include "Palette/DotFaces.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Game/Menus/DotFace.h"
#include "Game/Menus/RoomChibiMap.h"
#include "Hooks/HookManager.h"
#include "Palette/PlayerChibi.h"

namespace {

namespace Off = GameOffsets::DotFace;

using RowDrawFn = void(__thiscall*)(void* list, int row, int chara, const uint8_t* look, int layer);

PlayerChibi::Seat g_faces[RoomChibiMap::kSlots] = {};
RowDrawFn g_rowDraw = nullptr;

void PaintRow(uintptr_t list, int row, uintptr_t look)
{
	ChibiHolder::Holder holder = {};
	uint64_t steamId = 0;

	if (row < 0 || row >= RoomChibiMap::kSlots || look == 0 || !TryRead(look + Off::kRowSteamIdFromLook, steamId) ||
		!DotFace::Read(list + Off::kRowFaces + row * Off::kStride, holder))
	{
		return;
	}

	PlayerChibi::Paint(g_faces[row], holder, steamId);
}

void __fastcall HookedRowDraw(void* list, void*, int row, int chara, const uint8_t* look, int layer)
{
	g_rowDraw(list, row, chara, look, layer);
	PaintRow(reinterpret_cast<uintptr_t>(list), row, reinterpret_cast<uintptr_t>(look));
}

}

void DotFaces::Install()
{
	DotFace::Initialize();

	if (DotFace::RowDraw() == 0)
		return;

	HookManager::CreateAndEnableHook(reinterpret_cast<void*>(DotFace::RowDraw()),
		reinterpret_cast<void*>(&HookedRowDraw), reinterpret_cast<void**>(&g_rowDraw), "RoomListFace");
}
