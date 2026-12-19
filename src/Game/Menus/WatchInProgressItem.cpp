#include "Game/Menus/WatchInProgressItem.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Game/Menus/WatchItemRule.h"
#include "Hooks/HookManager.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/RoomWatch/RoomWatchViewer.h"

#include <cstdint>
#include <cstring>

namespace {

typedef void(__fastcall* MenuDrawFn)(void*);
typedef void(__fastcall* MenuCloseFn)(void*);
typedef void(__fastcall* TextDrawFn)(void*, void*, int, int, int, const char*, uint32_t, int);
typedef void(__fastcall* FirstItemFn)(void*, void*, int);

constexpr const char* kLabel = "Watch Match in Progress";
constexpr uint8_t kHiddenFlag = 1;
constexpr uint8_t kShownFlag = 0;
constexpr int kClosing = 1;
constexpr int kFirstItemMode = 1;

enum class LabelCheck
{
	Unchecked,
	Matches,
	Differs,
};

void* g_menuDrawTarget = nullptr;
MenuDrawFn g_menuDrawOriginal = nullptr;
void* g_textDrawTarget = nullptr;
TextDrawFn g_textDrawOriginal = nullptr;
void* g_firstItemTarget = nullptr;
FirstItemFn g_firstItemOriginal = nullptr;

bool g_hooked = false;
bool g_unavailable = false;
bool g_offering = false;
LabelCheck g_labelCheck = LabelCheck::Unchecked;
const char* g_firstLabel = nullptr;
WatchItemFlag g_flag;

uintptr_t Rva(uintptr_t rva)
{
	return GetGameBaseAddress() + rva;
}

uintptr_t Menu()
{
	return Rva(GameOffsets::RoomWatch::kRoomExtraMenu);
}

const char** Labels()
{
	return reinterpret_cast<const char**>(Rva(GameOffsets::RoomWatch::kRoomExtraMenuLabels));
}

uint8_t* FirstHiddenFlag()
{
	return reinterpret_cast<uint8_t*>(Menu() + GameOffsets::RoomWatch::kRoomExtraMenuHidden);
}

int ReadGameInt(uintptr_t rva)
{
	int value = 0;
	TryReadMemory(&value, reinterpret_cast<const void*>(Rva(rva)), sizeof(value));
	return value;
}

bool IsSeated()
{
	uint16_t order[2] = {};
	uint16_t local = 0;

	TryReadMemory(order, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomOrder)), sizeof(order));
	TryReadMemory(&local, reinterpret_cast<const void*>(Rva(GameOffsets::RoomWatch::kRoomLocalMember)), sizeof(local));

	return local == order[0] || local == order[1];
}

// MBTL loads localized strings from grpdat/Network/csv/extra_menu.csv into the labels array,
// so verify the slot holds a readable non-empty string rather than a single-language literal.
bool FirstLabelIsTheGames()
{
	if (g_labelCheck != LabelCheck::Unchecked)
		return g_labelCheck == LabelCheck::Matches;

	const char* label = nullptr;

	if (!TryReadMemory(&label, Labels(), sizeof(label)) || label == nullptr)
		return false;

	char text[64] = {};

	if (!TryReadMemory(text, label, sizeof(text) - 1) || text[0] == '\0')
		return false;

	g_firstLabel = label;
	g_labelCheck = LabelCheck::Matches;
	return true;
}

WatchItemRule::Room ReadRoom()
{
	const NetLink::Snapshot& link = NetLink::Current();

	WatchItemRule::Room room = {};
	room.enabled = g_settings.joinInProgress;
	room.inRoom = link.lobby != 0 && link.backend == NetLink::Backend_None;
	room.onRoomScreen = ReadGameInt(GameOffsets::RoomWatch::kSceneId) == GameOffsets::RoomWatch::kSceneNetwork;
	room.roomIdle = ReadGameInt(GameOffsets::RoomWatch::kRoomTaskState) == GameOffsets::RoomWatch::kRoomTaskIdle;
	room.seated = IsSeated();
	room.matchOnOffer = RoomWatchViewer::MatchOnOffer();
	room.watching = RoomWatchViewer::IsBusy();
	return room;
}

void PutFirstLabel(const char* label)
{
	TryWriteMemory(Labels(), &label, sizeof(label));
}

void __fastcall HookedMenuDraw(void* menu)
{
	if (!g_offering)
	{
		g_menuDrawOriginal(menu);
		return;
	}

	PutFirstLabel(kLabel);
	g_menuDrawOriginal(menu);
	PutFirstLabel(g_firstLabel);
}

void __fastcall HookedTextDraw(void* font, void* edx, int mode, int x, int y, const char* text, uint32_t colour,
	int layer)
{
	g_textDrawOriginal(font, edx, mode, x, y, text, colour, layer);

	// Items 0 and 1 share Labels()[0]; restore right after item 0 draws so item 1 keeps its own text.
	if (text == kLabel)
		PutFirstLabel(g_firstLabel);
}

void CloseMenu()
{
	const int closing = kClosing;
	TryWriteMemory(reinterpret_cast<void*>(Menu() + GameOffsets::RoomWatch::kRoomExtraMenuClosing), &closing,
		sizeof(closing));
	reinterpret_cast<MenuCloseFn>(Rva(GameOffsets::RoomWatch::kFnRoomExtraMenuClose))(reinterpret_cast<void*>(Menu()));
}

void __fastcall HookedFirstItem(void* self, void* edx, int mode)
{
	if (!g_offering || mode != kFirstItemMode)
	{
		g_firstItemOriginal(self, edx, mode);
		return;
	}

	NetLog::Write("room menu: Watch Match in Progress chosen");
	RoomWatchViewer::WatchInProgress();
	CloseMenu();
}

template <typename Fn>
bool InstallOrEnable(void*& targetSlot, Fn& originalSlot, uintptr_t rva, Fn detour, const char* label)
{
	if (targetSlot != nullptr)
		return HookManager::SetHookEnabled(targetSlot, true);

	void* const target = reinterpret_cast<void*>(Rva(rva));

	if (!HookManager::CreateAndEnableHook(target, reinterpret_cast<void*>(detour),
		reinterpret_cast<void**>(&originalSlot), label))
	{
		LOG("WatchInProgressItem: %s is not where this game version expects it", label);
		return false;
	}

	targetSlot = target;
	return true;
}

void ParkHooks()
{
	if (g_menuDrawTarget != nullptr)
		HookManager::SetHookEnabled(g_menuDrawTarget, false);
	if (g_textDrawTarget != nullptr)
		HookManager::SetHookEnabled(g_textDrawTarget, false);
	if (g_firstItemTarget != nullptr)
		HookManager::SetHookEnabled(g_firstItemTarget, false);

	g_hooked = false;
}

bool SetHooks(bool active)
{
	if (active == g_hooked)
		return g_hooked;

	if (!active)
	{
		ParkHooks();
		return false;
	}

	if (g_unavailable)
		return false;

	g_hooked = InstallOrEnable(g_menuDrawTarget, g_menuDrawOriginal, GameOffsets::RoomWatch::kFnRoomExtraMenuDraw,
		&HookedMenuDraw, "RoomExtraMenuDraw") &&
		InstallOrEnable(g_textDrawTarget, g_textDrawOriginal, GameOffsets::RoomWatch::kFnTextDraw,
			&HookedTextDraw, "RoomExtraMenuTextDraw") &&
		InstallOrEnable(g_firstItemTarget, g_firstItemOriginal, GameOffsets::RoomWatch::kFnRoomExtraMenuFirstItem,
			&HookedFirstItem, "RoomExtraMenuFirstItem");

	if (g_hooked)
		return true;

	ParkHooks();
	g_unavailable = true;
	NetLog::Write("room menu: Watch Match in Progress is off for this session, its hooks could not be installed");
	return false;
}

void WriteFirstFlag(uint8_t value)
{
	TryWriteMemory(FirstHiddenFlag(), &value, sizeof(value));
}

void ApplyFlag(bool offer)
{
	uint8_t current = kShownFlag;
	TryReadMemory(&current, FirstHiddenFlag(), sizeof(current));

	switch (g_flag.Update(offer, current != kShownFlag))
	{
	case WatchItemFlag::Write_Show:
		WriteFirstFlag(kShownFlag);
		return;
	case WatchItemFlag::Write_Restore:
		WriteFirstFlag(kHiddenFlag);
		return;
	default:
		return;
	}
}

void Announce(bool offer)
{
	if (offer == g_offering)
		return;

	NetLog::Write("room menu: Watch Match in Progress %s", offer ? "offered" : "withdrawn");
}

}

void WatchInProgressItem::OnFrame()
{
	const bool wanted = WatchItemRule::ShouldOffer(ReadRoom()) && FirstLabelIsTheGames();
	const bool offer = wanted && SetHooks(true);

	Announce(offer);
	g_offering = offer;
	ApplyFlag(offer);

	if (!offer && !g_flag.IsShowing())
		SetHooks(false);
}

bool WatchInProgressItem::IsOffered()
{
	return g_offering;
}
