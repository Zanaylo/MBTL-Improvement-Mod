#include "Replay/TakeoverPauseMenu.h"

#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Game/Menus/MenuItems.h"
#include "Hooks/HookManager.h"
#include "Replay/ReplayMap.h"
#include "Replay/ReplayTakeover.h"
#include "Replay/TakeoverMenu.h"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace {

namespace Menu = GameOffsets::PauseMenu;

struct ItemKey
{
	const char* name;
	int id;
};

struct ShownItem
{
	const void* item = nullptr;
	TakeoverAction action = TakeoverAction::None;
};

using AddItem_t = void(__stdcall*)(GameVector*, const ItemKey*, void*, int);
using MenuInput_t = int(__fastcall*)(uint8_t*, void*);

const char* const kSides[] = { "1P", "2P" };
constexpr int kSideCount = 2;

AddItem_t oAddItem = nullptr;
MenuInput_t oMenuInput = nullptr;

ShownItem g_items[TakeoverMenu::kMaxEntries];
std::atomic<int> g_itemCount{ 0 };
std::atomic<int> g_closingId{ MenuItems::kNoId };

template <typename T>
T& Field(uint8_t* menu, uintptr_t offset)
{
	return *reinterpret_cast<T*>(menu + offset);
}

bool Is(const ItemKey* key, const char* name)
{
	return key != nullptr && key->name != nullptr && std::strcmp(key->name, name) == 0;
}

void AppendEntries(GameVector& items, int closingId)
{
	TakeoverMenuEntry entries[TakeoverMenu::kMaxEntries];
	const int count = TakeoverMenu::Entries(ReplayTakeover::Session(), entries);
	const auto push = reinterpret_cast<MenuItems::Push_t>(ReplayMap::Addresses().pushMenuItem);
	int shown = 0;

	for (int i = 0; i < count; ++i)
	{
		const TakeoverMenuEntry& entry = entries[i];
		const MenuItems::Spec spec = { closingId, entry.label, entry.help, kSides, entry.picksSide ? kSideCount : 0,
			ReplayTakeover::Session().ControlledSide(), !entry.picksSide, entry.enabled };

		if (!MenuItems::Append(push, items, spec))
			break;

		g_items[shown].item = items.end[-1];
		g_items[shown].action = entry.action;
		++shown;
	}

	g_closingId.store(closingId);
	g_itemCount.store(shown);
}

void __stdcall HookedAddItem(GameVector* items, const ItemKey* key, void* ini, int enabled)
{
	if (Is(key, Menu::kContinue))
		g_itemCount.store(0);

	const bool nextRound = Is(key, Menu::kNextRound);
	const bool changesRound = nextRound || Is(key, Menu::kPreviousRound);

	if (!changesRound || !ReplayTakeover::CanOffer())
	{
		oAddItem(items, key, ini, enabled);
		return;
	}

	if (!ReplayTakeover::Session().IsRunning())
		oAddItem(items, key, ini, enabled);

	if (nextRound)
		AppendEntries(*items, key->id);
}

const ShownItem* Find(const void* item)
{
	const int count = g_itemCount.load();

	for (int i = 0; i < count; ++i)
	{
		if (g_items[i].item == item)
			return &g_items[i];
	}

	return nullptr;
}

int __fastcall HookedMenuInput(uint8_t* menu, void*)
{
	const int result = oMenuInput(menu, nullptr);

	if (g_itemCount.load() == 0 || Field<int>(menu, Menu::kState) != Menu::kStateClosing ||
		Field<int>(menu, Menu::kChosen) != g_closingId.load())
	{
		return result;
	}

	const GameVector& items = Field<GameVector>(menu, Menu::kItems);
	const int cursor = Field<int>(menu, Menu::kCursor);

	if (cursor < 0 || cursor >= items.Count())
		return result;

	const auto* const item = static_cast<const MenuItem*>(items.begin[cursor]);
	const ShownItem* const shown = Find(item);

	if (shown == nullptr)
		return result;

	Field<int>(menu, Menu::kChosen) = Menu::kChoseContinue;
	ReplayTakeover::Request(shown->action, item->current);
	LOG("TakeoverPauseMenu: chose \"%s\", %s", item->word, kSides[item->current == 1 ? 1 : 0]);
	return result;
}

}

bool TakeoverPauseMenu::Install()
{
	if (!ReplayTakeover::IsAvailable())
		return false;

	const ReplayAddresses& at = ReplayMap::Addresses();

	const bool installed = HookManager::CreateHook(at.pauseMenuAddItem, reinterpret_cast<void*>(&HookedAddItem),
			reinterpret_cast<void**>(&oAddItem), "TakeoverPauseMenu::AddItem") &&
		HookManager::CreateHook(at.pauseMenuInput, reinterpret_cast<void*>(&HookedMenuInput),
			reinterpret_cast<void**>(&oMenuInput), "TakeoverPauseMenu::Input");

	LOG("TakeoverPauseMenu: %s", installed ? "ready" : "could not hook the pause menu");
	return installed;
}

int TakeoverPauseMenu::ItemsShown()
{
	return g_itemCount.load();
}
