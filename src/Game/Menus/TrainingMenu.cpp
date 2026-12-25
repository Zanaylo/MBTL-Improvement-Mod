#include "Game/Menus/TrainingMenu.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Game/GameSound.h"
#include "Game/GameText.h"
#include "Game/Menus/ButtonPrompts.h"
#include "Game/Menus/ChoicePicker.h"
#include "Game/Menus/ChoicePickerView.h"
#include "Game/Menus/DelayEditor.h"
#include "Game/Menus/MenuItems.h"
#include "Game/Menus/MenuPad.h"
#include "Game/Menus/MenuRows.h"
#include "Game/Menus/RowMarks.h"
#include "Game/Menus/TrainingPageOrder.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Training/GameState.h"

#include <imgui.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

namespace {

namespace MenuOff = GameOffsets::TrainingMenu;

constexpr DWORD kActiveMs = 250;
constexpr int kMaxClients = 4;
constexpr int kAppendFaulted = -1;
constexpr int kMaxSnapshotPages = 16;
constexpr int kMaxSnapshotRows = 32;
constexpr int kMaxVisibleRows = 10;
constexpr int kMaxReorderItems = 512;
constexpr int kFirstTitleId = 0x1F00;
constexpr const char* kFooterPrompt =
	"%%DPAD_V%%<kg_select> %%DPAD_H%%<kg_change> %%TRIANGLE%%%s%s %%L1%%or%%R1%%<kg_move_category> %%OK%%%s "
	"%%CANCEL%%or%%START%%<kg_return_to_battle>";
constexpr const char* kDelayButton = " %SQUARE%Delay Settings";
constexpr const char* kDelayPrompt = "%%DPAD_H%%1F %%DPAD_V%%10F %%OK%%<kg_confirm> %%CANCEL%%%s";
constexpr const char* kPickerPrompt = "%%DPAD_V%%<kg_select> %%OK%%<kg_confirm> %%CANCEL%%%s";

static_assert(sizeof(GameVector) == MenuOff::kVectorStride, "the menu vectors are 12 bytes apart");

struct RowSnapshot
{
	int itemIndex = 0;
	int id = 0;
	int type = 0;
	int current = 0;
	int choiceCount = 0;
	int maximum = 0;
	uint32_t colour = MenuOff::kDefaultColour;
	char word[96] = {};
	char value[96] = {};
	bool marked = false;
	bool editing = false;
	RowMarks::Texts marks;
	char info[256] = {};
};

struct HorizontalSnapshot
{
	bool active = false;
	int pageCount = 0;
	int activePage = 0;
	int rowCount = 0;
	int selectedRow = 0;
	char pageTitles[kMaxSnapshotPages][64] = {};
	RowSnapshot rows[kMaxSnapshotRows] = {};
	ChoicePickerView picker;
};

using BuildFn = int(__fastcall*)(void* self, void* unused);
using UpdateInputFn = int(__fastcall*)(void* self, void* unused);
using OnActionFn = int(__fastcall*)(void* self, void* unused, int itemId, int flag);
using CloseFn = int(__fastcall*)(void* self, void* unused, int actionId);
using MoveCursorFn = int(__fastcall*)(void* self, void* unused, int delta);
using JumpCategoryFn = int(__fastcall*)(void* self, void* unused, int delta);
using ChangeValueFn = int(__fastcall*)(void* self, void* unused, int delta);
using DrawFn = void(__cdecl*)();
using ReallocateFn = void*(__fastcall*)(void* vec, void* unused, void* where, const void* value);

struct MenuAnchors
{
	uint8_t* buildFn = nullptr;
	uint8_t* updateInputFn = nullptr;
	uint8_t* onActionFn = nullptr;
	uint8_t* drawFn = nullptr;
	uint8_t* moveCursorFn = nullptr;
	uint8_t* jumpCategoryFn = nullptr;
	uint8_t* footerPromptFn = nullptr;
	CloseFn closeFn = nullptr;
	ChangeValueFn changeValueFn = nullptr;
	MenuItems::Push_t pushItemFn = nullptr;
	ReallocateFn reallocFn = nullptr;
	uintptr_t instanceGlobal = 0;
};

MenuAnchors g_anchors;
BuildFn g_buildOriginal = nullptr;
UpdateInputFn g_updateInputOriginal = nullptr;
OnActionFn g_onActionOriginal = nullptr;
DrawFn g_drawOriginal = nullptr;
MoveCursorFn g_moveCursorOriginal = nullptr;
JumpCategoryFn g_jumpCategoryOriginal = nullptr;

TrainingMenu::IClient* g_clients[kMaxClients] = {};
int g_clientCount = 0;
bool g_installed = false;
std::atomic<void*> g_owner{ nullptr };
std::atomic<DWORD> g_lastUpdate{ 0 };
std::atomic<long> g_builds{ 0 };
std::atomic<bool> g_horizontalActive{ false };
std::atomic<int> g_pendingPageDelta{ 0 };
void* g_menu = nullptr;
char g_status[160] = "not initialized";

std::mutex g_snapMutex;
// MSVC /GL placed a static HorizontalSnapshot in .rdata; the first write from PublishSnapshot faulted.
std::unique_ptr<HorizontalSnapshot> g_snapshot;
ChoicePicker g_picker;
DelayEditor g_delay;
int g_viewScroll = 0;
int g_lastScrollPage = -1;

void* g_reorderItems[kMaxReorderItems] = {};
int g_reorderIndex[kMaxReorderItems] = {};

template <typename T>
T& Field(void* menu, uintptr_t offset)
{
	return *reinterpret_cast<T*>(static_cast<uint8_t*>(menu) + offset);
}

GameVector& Items(void* menu)
{
	return Field<GameVector>(menu, MenuOff::kItems);
}

GameVector& CategoryStarts(void* menu)
{
	return Field<GameVector>(menu, MenuOff::kCategoryStarts);
}

GameVector& VisibleRows(void* menu)
{
	return Field<GameVector>(menu, MenuOff::kVisibleRows);
}

bool HoldsMenu(void* menu)
{
	return menu != nullptr && g_owner.load(std::memory_order_acquire) == menu;
}

bool HasSubModalOpen(void* menu)
{
	return Field<void*>(menu, MenuOff::kSubModal0) != nullptr ||
		Field<void*>(menu, MenuOff::kSubModal1) != nullptr ||
		Field<void*>(menu, MenuOff::kSubModal2) != nullptr ||
		Field<void*>(menu, MenuOff::kSubModal3) != nullptr ||
		Field<void*>(menu, MenuOff::kSubModal4) != nullptr;
}

bool OwnsNativeBody(void* menu)
{
	return !g_settings.streamerMode &&
		g_settings.horizontalMainMenu &&
		HoldsMenu(menu) &&
		Field<int>(menu, MenuOff::kBuilt) == 1;
}

bool IsInteractive(void* menu)
{
	return HoldsMenu(menu) &&
		Field<int>(menu, MenuOff::kBuilt) == 1 &&
		Field<int>(menu, MenuOff::kState) == MenuOff::kStateInteractive &&
		Field<int>(menu, MenuOff::kWindowShown) != 0 &&
		Field<int>(menu, MenuOff::kWindowActive) != 0 &&
		!HasSubModalOpen(menu);
}

bool CanUseHorizontalMode(void* menu)
{
	return OwnsNativeBody(menu) && IsInteractive(menu);
}

TrainingMenu::IClient* MarksOwner(int id)
{
	for (int i = 0; i < g_clientCount; ++i)
	{
		if (g_clients[i]->HasMarks(id))
			return g_clients[i];
	}

	return nullptr;
}

RowMarks MarksOf(const TrainingMenu::IClient& owner, int id)
{
	return { owner.IsChecked(id), owner.Delay(id), g_delay.IsOpen() && g_delay.ItemId() == id };
}

int ChoiceCount(const MenuItem& item)
{
	return item.choicesBegin == nullptr || item.choicesEnd < item.choicesBegin
		? 0 : static_cast<int>(item.choicesEnd - item.choicesBegin);
}

MenuItem* FindItem(void* menu, int id)
{
	if (menu == nullptr)
		return nullptr;

	const GameVector& items = Items(menu);
	if (items.begin == nullptr || items.end < items.begin)
		return nullptr;

	for (void** at = items.begin; at != items.end; ++at)
	{
		MenuItem* const item = static_cast<MenuItem*>(*at);
		if (item != nullptr && item->id == id)
			return item;
	}

	return nullptr;
}

MenuItem* FindList(void* menu, int id)
{
	MenuItem* const item = FindItem(menu, id);
	if (item == nullptr || (item->type != MenuOff::kItemTypeList && item->type != MenuOff::kItemTypeListAlt))
		return nullptr;

	return item;
}

bool PushItem(GameVector& items, const MenuItem& item)
{
	return MenuItems::Push(g_anchors.pushItemFn, items, item);
}

bool PushIndex(GameVector& vec, int index)
{
	if (vec.end != vec.capacity)
	{
		*reinterpret_cast<int*>(vec.end) = index;
		++vec.end;
		return true;
	}

	if (g_anchors.reallocFn == nullptr)
		return false;

	g_anchors.reallocFn(&vec, nullptr, vec.end, &index);
	return true;
}

bool AppendItem(void* menu, const TrainingMenu::ItemSpec& spec)
{
	if (spec.choicesOf == TrainingMenu::kNoValue)
		return MenuItems::Append(g_anchors.pushItemFn, Items(menu), spec);

	const MenuItem* const source = FindList(menu, spec.choicesOf);
	return source != nullptr && MenuItems::AppendLike(g_anchors.pushItemFn, Items(menu), *source, spec);
}

bool AppendTitle(GameVector& items, const TrainingMenu::PageSpec& spec, int titleId)
{
	MenuItem title = MenuItems::Blank();
	title.word = spec.title;
	title.info = spec.info;
	title.id = titleId;
	title.type = MenuOff::kItemTypeTitle;
	return PushItem(items, title);
}

int RowOf(void* menu, int id)
{
	const GameVector& items = Items(menu);
	const int count = items.Count();

	for (int row = 0; row < count; ++row)
	{
		const MenuItem* const item = static_cast<const MenuItem*>(items.begin[row]);
		if (item != nullptr && item->id == id)
			return row;
	}

	return -1;
}

bool MoveToLastPage(void* menu, const TrainingMenu::ItemSpec& spec)
{
	const int row = RowOf(menu, spec.id);
	GameVector& items = Items(menu);
	if (row < 0)
		return false;

	if (!MenuItems::Rename(*static_cast<MenuItem*>(items.begin[row]), spec.word))
		LOG("TrainingMenu: item 0x%X keeps the game's name", spec.id);

	GameVector& categories = CategoryStarts(menu);
	MenuRows::MoveToEnd(items.begin, items.Count(), row);
	MenuRows::CloseGap(reinterpret_cast<int*>(categories.begin), categories.Count(), row);
	return true;
}

bool AddRow(void* menu, const TrainingMenu::IClient& client, int index)
{
	TrainingMenu::ItemSpec spec = client.Item(index);
	char word[96] = {};

	if (client.HasMarks(spec.id))
	{
		MarksOf(client, spec.id).Format(spec.word, word, sizeof(word));
		spec.word = word;
	}

	if (spec.moved)
		return MoveToLastPage(menu, spec);

	const int row = Items(menu).Count();
	return AppendItem(menu, spec) && PushIndex(VisibleRows(menu), row);
}

int AppendPage(void* menu, const TrainingMenu::IClient& client, int count, int titleId)
{
	GameVector& items = Items(menu);
	GameVector& visible = VisibleRows(menu);
	const int titleRow = items.Count();

	if (!AppendTitle(items, client.Page(), titleId) || !PushIndex(CategoryStarts(menu), titleRow) ||
		!PushIndex(visible, titleRow))
	{
		return 0;
	}

	int added = 0;
	while (added < count && AddRow(menu, client, added))
		++added;

	return added;
}

int AppendSections(void* menu)
{
	int totalItems = 0;
	int sectionsAdded = 0;

	for (int c = 0; c < g_clientCount; ++c)
	{
		const TrainingMenu::IClient& client = *g_clients[c];
		const int count = (std::min)(client.ItemCount(), TrainingMenu::kMaxItems);
		if (count <= 0 || FindItem(menu, kFirstTitleId + c) != nullptr)
			continue;

		const int added = AppendPage(menu, client, count, kFirstTitleId + c);

		totalItems += added;
		sectionsAdded += added > 0 ? 1 : 0;
	}

	if (sectionsAdded > 0)
		sprintf_s(g_status, "%d item(s) across %d section(s) in training menu", totalItems, sectionsAdded);

	return totalItems;
}

int AppendSectionsGuarded(void* menu)
{
	__try
	{
		return AppendSections(menu);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return kAppendFaulted;
	}
}

bool ActiveCategoryRange(void* menu, int& outPage, int& outStart, int& outEnd)
{
	const GameVector& items = Items(menu);
	const GameVector& cats = CategoryStarts(menu);
	const int itemCount = items.Count();
	const int catCount = cats.Count();
	if (itemCount <= 0 || catCount <= 0)
		return false;

	const int* const catStarts = reinterpret_cast<const int*>(cats.begin);
	const int cursor = Field<int>(menu, MenuOff::kCursor);

	int page = 0;
	for (int i = 0; i < catCount; ++i)
	{
		if (catStarts[i] <= cursor)
			page = i;
		else
			break;
	}

	const int start = catStarts[page];
	const int end = (page + 1 < catCount) ? catStarts[page + 1] : itemCount;
	if (start < 0 || start >= itemCount || end <= start)
		return false;

	outPage = page;
	outStart = start;
	outEnd = end;
	return true;
}

bool ActiveCategoryItemRange(void* menu, int& outFirst, int& outLast)
{
	int page = 0;
	int start = 0;
	int end = 0;
	if (!ActiveCategoryRange(menu, page, start, end))
		return false;

	const GameVector& items = Items(menu);
	int first = -1;
	int last = -1;
	for (int i = start; i < end; ++i)
	{
		const MenuItem* const item = static_cast<const MenuItem*>(items.begin[i]);
		if (item == nullptr || item->type == MenuOff::kItemTypeTitle || item->shown == 0)
			continue;

		if (first < 0)
			first = i;
		last = i;
	}

	if (first < 0 || last < first)
		return false;

	outFirst = first;
	outLast = last;
	return true;
}

void SkipHeaderRow(void* menu)
{
	const GameVector& items = Items(menu);
	const int count = items.Count();
	int& cursor = Field<int>(menu, MenuOff::kCursor);
	if (cursor < 0 || cursor >= count)
		return;

	const MenuItem* const item = static_cast<const MenuItem*>(items.begin[cursor]);
	if (item != nullptr && item->type == MenuOff::kItemTypeTitle)
	{
		int first = 0;
		int last = 0;
		if (ActiveCategoryItemRange(menu, first, last))
			cursor = first;
	}
}

void CapturePicker(void* menu, ChoicePickerView& out)
{
	const MenuItem* const item = g_picker.IsOpen() ? FindList(menu, g_picker.ItemId()) : nullptr;
	if (item == nullptr || ChoiceCount(*item) != g_picker.Count())
		return;

	out.open = true;
	out.count = g_picker.Count();
	out.first = g_picker.First();
	out.selected = g_picker.Selected();
	out.rows = g_picker.Rows();
	GameText::ToOverlay(item->word, out.title, sizeof(out.title));

	for (int i = 0; i < out.rows; ++i)
	{
		const MenuItem* const choice = item->choicesBegin[out.first + i];
		if (choice != nullptr)
			GameText::ToOverlay(choice->word, out.choices[i], sizeof(out.choices[i]));
	}
}

bool CaptureHorizontalSnapshot(void* menu, HorizontalSnapshot& out)
{
	out = HorizontalSnapshot{};

	const GameVector& items = Items(menu);
	const GameVector& cats = CategoryStarts(menu);
	const int itemCount = items.Count();
	const int catCount = cats.Count();
	if (itemCount <= 0 || catCount <= 0)
		return false;

	int activePage = 0;
	int start = 0;
	int end = 0;
	if (!ActiveCategoryRange(menu, activePage, start, end))
		return false;

	const int* const catStarts = reinterpret_cast<const int*>(cats.begin);
	const int pages = catCount < kMaxSnapshotPages ? catCount : kMaxSnapshotPages;
	out.pageCount = pages;
	out.activePage = activePage < pages ? activePage : 0;

	for (int p = 0; p < pages; ++p)
	{
		const int idx = catStarts[p];
		if (idx >= 0 && idx < itemCount && items.begin[idx] != nullptr)
		{
			const MenuItem* const hdr = static_cast<const MenuItem*>(items.begin[idx]);
			GameText::ToOverlay(hdr->word, out.pageTitles[p], sizeof(out.pageTitles[p]));
		}
	}

	const int cursor = Field<int>(menu, MenuOff::kCursor);
	out.rowCount = 0;
	out.selectedRow = 0;

	for (int i = start; i < end && out.rowCount < kMaxSnapshotRows; ++i)
	{
		const MenuItem* const item = static_cast<const MenuItem*>(items.begin[i]);
		if (item == nullptr || item->type == MenuOff::kItemTypeTitle || item->shown == 0)
			continue;

		RowSnapshot& row = out.rows[out.rowCount];
		row.itemIndex = i;
		row.id = item->id;
		row.type = item->type;
		row.current = item->current;
		row.choiceCount = ChoiceCount(*item);
		row.maximum = item->maximum;
		row.colour = item->colour;

		GameText::ToOverlay(item->word, row.word, sizeof(row.word));
		GameText::ToOverlay(item->info, row.info, sizeof(row.info));

		if (MarksOwner(item->id) != nullptr)
		{
			row.marked = true;
			row.marks = RowMarks::Strip(row.word);
			row.editing = g_delay.IsOpen() && g_delay.ItemId() == item->id;
		}

		if ((item->type == MenuOff::kItemTypeList || item->type == MenuOff::kItemTypeListAlt) &&
			row.choiceCount > 0 && item->current >= 0 && item->current < row.choiceCount &&
			item->choicesBegin[item->current] != nullptr)
		{
			GameText::ToOverlay(item->choicesBegin[item->current]->word, row.value, sizeof(row.value));
		}
		else if (item->type == MenuOff::kItemTypeGauge)
		{
			sprintf_s(row.value, "%d", item->current);
		}

		if (i == cursor)
			out.selectedRow = out.rowCount;

		++out.rowCount;
	}

	CapturePicker(menu, out.picker);
	out.active = out.rowCount > 0;
	return out.active;
}

bool CaptureSnapshotGuarded(void* menu, HorizontalSnapshot& out)
{
	__try
	{
		return CaptureHorizontalSnapshot(menu, out);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		out = HorizontalSnapshot{};
		return false;
	}
}

void PublishSnapshot(void* menu)
{
	if (!CanUseHorizontalMode(menu))
	{
		g_horizontalActive.store(false, std::memory_order_release);
		return;
	}

	std::lock_guard<std::mutex> lock(g_snapMutex);
	g_horizontalActive.store(CaptureSnapshotGuarded(menu, *g_snapshot), std::memory_order_release);
}

int ReadPages(void* menu, TrainingPageOrder::Page* pages)
{
	const GameVector& items = Items(menu);
	const GameVector& categories = CategoryStarts(menu);
	const int count = categories.Count();
	if (count > TrainingPageOrder::kMaxPages)
		return 0;

	const int* const starts = reinterpret_cast<const int*>(categories.begin);
	for (int page = 0; page < count; ++page)
	{
		const int title = starts[page];
		const MenuItem* const item = title >= 0 && title < items.Count()
			? static_cast<const MenuItem*>(items.begin[title])
			: nullptr;
		if (item == nullptr || item->word == nullptr)
			return 0;

		strncpy_s(pages[page].key, item->word, _TRUNCATE);
		GameText::ToOverlay(item->word, pages[page].name, sizeof(pages[page].name));
	}

	return count;
}

bool IsIdentity(const int* order, int count)
{
	for (int i = 0; i < count; ++i)
	{
		if (order[i] != i)
			return false;
	}

	return true;
}

int PageEnd(const int* starts, int pageCount, int page, int itemCount)
{
	return page + 1 < pageCount ? starts[page + 1] : itemCount;
}

void RemapVisibleRows(GameVector& visible, int itemCount)
{
	int* const rows = reinterpret_cast<int*>(visible.begin);
	const int count = visible.Count();

	for (int i = 0; i < count; ++i)
	{
		if (rows[i] >= 0 && rows[i] < itemCount)
			rows[i] = g_reorderIndex[rows[i]];

		for (int j = i; j > 0 && rows[j - 1] > rows[j]; --j)
		{
			const int swapped = rows[j - 1];
			rows[j - 1] = rows[j];
			rows[j] = swapped;
		}
	}
}

void ApplyPageOrder(void* menu, const int* order, int pageCount)
{
	GameVector& items = Items(menu);
	int* const starts = reinterpret_cast<int*>(CategoryStarts(menu).begin);
	const int itemCount = items.Count();
	if (itemCount > kMaxReorderItems || pageCount <= 0 || starts[0] < 0)
		return;

	int position = 0;
	for (; position < starts[0]; ++position)
	{
		g_reorderItems[position] = items.begin[position];
		g_reorderIndex[position] = position;
	}

	int newStarts[TrainingPageOrder::kMaxPages] = {};
	for (int k = 0; k < pageCount; ++k)
	{
		const int page = order[k];
		newStarts[k] = position;

		for (int old = starts[page]; old < PageEnd(starts, pageCount, page, itemCount); ++old)
		{
			g_reorderItems[position] = items.begin[old];
			g_reorderIndex[old] = position++;
		}
	}

	if (position != itemCount)
		return;

	int& category = Field<int>(menu, MenuOff::kCategoryIndex);
	int& cursor = Field<int>(menu, MenuOff::kCursor);
	for (int k = 0; k < pageCount; ++k)
	{
		if (order[k] == category)
		{
			category = k;
			break;
		}
	}

	std::memcpy(items.begin, g_reorderItems, sizeof(void*) * itemCount);
	std::memcpy(starts, newStarts, sizeof(int) * pageCount);
	RemapVisibleRows(VisibleRows(menu), itemCount);

	if (cursor >= 0 && cursor < itemCount)
		cursor = g_reorderIndex[cursor];
}

bool ApplyPageOrderGuarded(void* menu, const int* order, int pageCount)
{
	__try
	{
		ApplyPageOrder(menu, order, pageCount);
		return true;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

void ArrangePages(void* menu, bool freshlyBuilt)
{
	TrainingPageOrder::Page pages[TrainingPageOrder::kMaxPages] = {};
	const int count = ReadPages(menu, pages);
	if (count <= 0)
		return;

	if (freshlyBuilt)
		TrainingPageOrder::Remember(pages, count);

	int order[TrainingPageOrder::kMaxPages] = {};
	TrainingPageOrder::Arrange(pages, count, order);
	if (IsIdentity(order, count))
		return;

	if (!ApplyPageOrderGuarded(menu, order, count))
		LOG("TrainingMenu: reordering the pages faulted");
}

int __fastcall HookedBuild(void* menu, void* unused)
{
	g_owner.store(nullptr, std::memory_order_release);
	g_horizontalActive.store(false, std::memory_order_release);
	g_picker.Close();
	g_delay.Close();

	const int built = g_buildOriginal(menu, unused);
	g_builds.fetch_add(1, std::memory_order_relaxed);

	if (built == 0 || Settings::IsStreamerModeFrozen() || !GameState::AllowsTrainingTools())
		return built;

	const int added = AppendSectionsGuarded(menu);
	if (added == kAppendFaulted)
	{
		sprintf_s(g_status, "adding sections to training menu faulted");
		LOG("TrainingMenu: %s", g_status);
		return built;
	}

	if (added > 0)
	{
		g_owner.store(menu, std::memory_order_release);
		ArrangePages(menu, true);
		if (g_builds.load(std::memory_order_relaxed) == 1)
			LOG("TrainingMenu: built native training menu, %s", g_status);
	}

	return built;
}

int __fastcall HookedMoveCursor(void* menu, void* unused, int delta)
{
	if (CanUseHorizontalMode(menu) && delta != 0)
	{
		int first = 0;
		int last = 0;
		if (ActiveCategoryItemRange(menu, first, last))
		{
			const int cursor = Field<int>(menu, MenuOff::kCursor);
			int target = cursor + delta;
			if (target < first)
				target = last;
			else if (target > last)
				target = first;

			const int adjusted = target - cursor;
			if (adjusted == 0)
				return 1;

			return g_moveCursorOriginal(menu, unused, adjusted);
		}
	}

	return g_moveCursorOriginal(menu, unused, delta);
}

void MoveCursorToPageTitle(void* menu)
{
	const GameVector& categories = CategoryStarts(menu);
	const int page = Field<int>(menu, MenuOff::kCategoryIndex);
	if (page < 0 || page >= categories.Count())
		return;

	Field<int>(menu, MenuOff::kCursor) = reinterpret_cast<const int*>(categories.begin)[page];
}

int __fastcall HookedJumpCategory(void* menu, void* unused, int delta)
{
	const bool horizontal = CanUseHorizontalMode(menu);

	// The game leaves a page backwards only from its title row; from any other row it just returns to the title.
	if (horizontal && delta < 0)
		MoveCursorToPageTitle(menu);

	const int result = g_jumpCategoryOriginal(menu, unused, delta);

	if (horizontal)
		SkipHeaderRow(menu);

	return result;
}

MenuItem* SelectedItem(void* menu)
{
	const GameVector& items = Items(menu);
	const int cursor = Field<int>(menu, MenuOff::kCursor);
	return cursor < 0 || cursor >= items.Count() ? nullptr : static_cast<MenuItem*>(items.begin[cursor]);
}

bool OpenPicker(void* menu)
{
	const MenuItem* const selected = SelectedItem(menu);
	const MenuItem* const item = selected == nullptr ? nullptr : FindList(menu, selected->id);
	if (item == nullptr || !g_picker.Open(item->id, ChoiceCount(*item), item->current))
		return false;

	GameSound::PlayConfirm();
	return true;
}

void ApplyPicked(void* menu)
{
	const MenuItem* const item = SelectedItem(menu);
	if (item == nullptr || item->id != g_picker.ItemId() || ChoiceCount(*item) != g_picker.Count())
		return;

	const int delta = g_picker.Selected() - item->current;
	if (delta == 0)
		GameSound::PlayConfirm();
	else
		g_anchors.changeValueFn(menu, nullptr, delta);
}

bool RunPicker(void* menu, const MenuPad::State& pad)
{
	if (g_anchors.changeValueFn == nullptr || !CanUseHorizontalMode(menu))
	{
		g_picker.Close();
		return false;
	}

	if (!g_picker.IsOpen())
		return pad.openMenu && OpenPicker(menu);

	if (pad.confirm)
		ApplyPicked(menu);

	if (pad.confirm || pad.cancel || pad.openMenu)
	{
		g_picker.Close();
		return true;
	}

	const int before = g_picker.Selected();
	g_picker.Step(pad.vertical);
	g_picker.Page(pad.horizontal);

	if (g_picker.Selected() != before)
		GameSound::PlayCursor();

	return true;
}

void ShowMarks(void* menu)
{
	const GameVector& items = Items(menu);

	for (int i = 0; i < items.Count(); ++i)
	{
		MenuItem* const item = static_cast<MenuItem*>(items.begin[i]);
		const TrainingMenu::IClient* const owner = item == nullptr ? nullptr : MarksOwner(item->id);
		if (owner == nullptr)
			continue;

		char word[96] = {};
		char shown[96] = {};
		strncpy_s(word, item->word, _TRUNCATE);
		RowMarks::Strip(word);
		MarksOf(*owner, item->id).Format(word, shown, sizeof(shown));

		if (std::strcmp(shown, item->word) != 0)
			MenuItems::Rename(*item, shown);
	}
}

bool OpenDelay(void* menu)
{
	const MenuItem* const item = SelectedItem(menu);
	const TrainingMenu::IClient* const owner = item == nullptr ? nullptr : MarksOwner(item->id);
	if (owner == nullptr)
		return false;

	g_delay.Open(item->id, owner->Delay(item->id), TrainingMenu::kMaxDelay);
	GameSound::PlayConfirm();
	return true;
}

bool RunDelay(void* menu, const MenuPad::State& pad)
{
	if (!g_delay.IsOpen())
		return !g_picker.IsOpen() && pad.delay && OpenDelay(menu);

	const int before = g_delay.Frames();

	if (pad.cancel)
		g_delay.Revert();
	else
		g_delay.Step(pad.horizontal, pad.vertical);

	if (g_delay.Frames() != before)
	{
		if (TrainingMenu::IClient* const owner = MarksOwner(g_delay.ItemId()))
			owner->SetDelay(g_delay.ItemId(), g_delay.Frames());

		GameSound::PlayCursor();
	}

	if (pad.confirm || pad.cancel || pad.delay)
	{
		g_delay.Close();
		GameSound::PlayConfirm();
	}

	return true;
}

bool RunCheck(void* menu, const MenuPad::State& pad)
{
	if (!pad.confirm || g_picker.IsOpen())
		return false;

	const MenuItem* const item = SelectedItem(menu);
	TrainingMenu::IClient* const owner = item == nullptr ? nullptr : MarksOwner(item->id);
	if (owner == nullptr || !owner->ToggleCheck(item->id))
		return false;

	GameSound::PlayConfirm();
	return true;
}

bool RunModInput(void* menu)
{
	MenuPad::State pad;
	if (!IsInteractive(menu))
	{
		g_picker.Close();
		g_delay.Close();
		return false;
	}

	if (!MenuPad::Read(Field<int>(menu, MenuOff::kPlayer), pad))
		return false;

	return RunDelay(menu, pad) || RunCheck(menu, pad) || RunPicker(menu, pad);
}

int __fastcall HookedUpdateInput(void* menu, void* unused)
{
	g_lastUpdate.store(GetTickCount(), std::memory_order_release);
	g_menu = menu;

	if (CanUseHorizontalMode(menu))
	{
		SkipHeaderRow(menu);

		const int pendingDelta = g_pendingPageDelta.exchange(0, std::memory_order_acq_rel);
		if (pendingDelta != 0 && !g_picker.IsOpen() && g_jumpCategoryOriginal != nullptr)
			HookedJumpCategory(menu, unused, pendingDelta);
	}

	if (HoldsMenu(menu))
	{
		if (TrainingPageOrder::TakeRequest())
			ArrangePages(menu, false);

		for (int i = 0; i < g_clientCount; ++i)
		{
			if (g_clients[i] != nullptr)
				g_clients[i]->BeforeUpdate();
		}
	}

	const int result = RunModInput(menu) ? 1 : g_updateInputOriginal(menu, unused);

	if (HoldsMenu(menu))
	{
		for (int i = 0; i < g_clientCount; ++i)
		{
			if (g_clients[i] != nullptr)
				g_clients[i]->AfterUpdate();
		}

		ShowMarks(menu);
	}

	if (CanUseHorizontalMode(menu))
		SkipHeaderRow(menu);

	PublishSnapshot(menu);
	g_menu = nullptr;
	return result;
}

int __fastcall HookedOnAction(void* menu, void* unused, int itemId, int flag)
{
	if (flag == 0 && HoldsMenu(menu))
	{
		g_menu = menu;
		bool handled = false;

		for (int i = 0; i < g_clientCount; ++i)
		{
			if (g_clients[i] != nullptr && g_clients[i]->OnConfirm(itemId))
			{
				handled = true;
				break;
			}
		}

		g_menu = nullptr;
		if (handled)
			return 1;
	}

	return g_onActionOriginal(menu, unused, itemId, flag);
}

const char* TagOr(const char* tag, const char* fallback)
{
	char shown[64] = {};
	GameText::ResolveTags(tag, shown, sizeof(shown));
	return shown[0] == '\0' || std::strchr(shown, '<') != nullptr ? fallback : tag;
}

struct Prompts
{
	char menu[256] = {};
	char withMarks[288] = {};
	char picker[128] = {};
	char delay[128] = {};

	Prompts()
	{
		const char* const open = TagOr("<kg_menu>", "Menu");
		const char* const cancel = TagOr("<kg_cancel>", "Cancel");
		sprintf_s(menu, kFooterPrompt, open, "", "<kg_confirm>");
		sprintf_s(withMarks, kFooterPrompt, open, kDelayButton, "On/Off");
		sprintf_s(picker, kPickerPrompt, cancel);
		sprintf_s(delay, kDelayPrompt, cancel);
	}
};

const char* CurrentPrompt(void* menu)
{
	static const Prompts s_prompts;
	if (g_delay.IsOpen())
		return s_prompts.delay;

	if (g_picker.IsOpen())
		return s_prompts.picker;

	const MenuItem* const item = SelectedItem(menu);
	return item != nullptr && MarksOwner(item->id) != nullptr ? s_prompts.withMarks : s_prompts.menu;
}

void DrawFooterPrompt(void* menu, int alpha)
{
	const uintptr_t prompt = reinterpret_cast<uintptr_t>(g_anchors.footerPromptFn);
	if (prompt == 0)
		return;

	const char* const text = CurrentPrompt(menu);
	const uint32_t tint = (static_cast<uint32_t>(alpha) << MenuOff::kAlphaShift) | MenuOff::kFooterTint;
	const int layer = Field<int>(menu, MenuOff::kLayer) + 1;
	const int scroll = Field<int>(menu, MenuOff::kPromptScroll);
	const int x = MenuOff::kFooterX;
	const int y = MenuOff::kFooterY;

	__asm
	{
		push scroll
		push text
		push 0
		push 0
		push layer
		push tint
		push text
		push 0
		mov ecx, x
		mov edx, y
		mov eax, prompt
		call eax
		add esp, 0x20
	}
}

void DrawWithoutNativeBody(void* menu)
{
	int& alpha = Field<int>(menu, MenuOff::kWindowAlpha);
	const int shown = alpha;

	alpha = 0;
	g_drawOriginal();
	alpha = shown;

	if (g_horizontalActive.load(std::memory_order_acquire))
		DrawFooterPrompt(menu, shown);
}

void __cdecl HookedDraw()
{
	void* live = nullptr;
	if (g_anchors.instanceGlobal == 0 || !TryRead(g_anchors.instanceGlobal, live) || !OwnsNativeBody(live))
	{
		g_horizontalActive.store(false, std::memory_order_release);
		g_drawOriginal();
		return;
	}

	if (!CanUseHorizontalMode(live))
		g_horizontalActive.store(false, std::memory_order_release);
	else if (!g_horizontalActive.load(std::memory_order_acquire))
		PublishSnapshot(live);

	DrawWithoutNativeBody(live);
}

void DrawDiamond(ImDrawList* draw, float cx, float cy, float r, ImU32 fill, ImU32 border)
{
	const ImVec2 pts[4] = {
		ImVec2(cx, cy - r),
		ImVec2(cx + r, cy),
		ImVec2(cx, cy + r),
		ImVec2(cx - r, cy),
	};
	draw->AddConvexPolyFilled(pts, 4, fill);
	draw->AddPolyline(pts, 4, border, 1.2f, ImDrawFlags_Closed);
}

void DrawCheck(ImDrawList* draw, float x, float centerY, float scale, bool checked)
{
	const ImVec2 points[] = {
		ImVec2(x, centerY),
		ImVec2(x + 6.0f * scale, centerY + 6.0f * scale),
		ImVec2(x + 17.0f * scale, centerY - 7.0f * scale),
	};
	const int count = static_cast<int>(std::size(points));
	draw->AddPolyline(points, count, IM_COL32(6, 12, 28, 230), 6.0f * scale);
	draw->AddPolyline(points, count, checked ? IM_COL32(255, 222, 40, 255) : IM_COL32(128, 138, 154, 255), 3.6f * scale);
}

ImU32 ArgbToImU32(uint32_t argb)
{
	const uint32_t a = (argb >> 24) & 0xFFu;
	const uint32_t r = (argb >> 16) & 0xFFu;
	const uint32_t g = (argb >> 8) & 0xFFu;
	const uint32_t b = argb & 0xFFu;
	return IM_COL32(r, g, b, a);
}

uint8_t* FooterPromptIn(uint8_t* drawFn)
{
	const size_t length = ImageScanner::FunctionLength(drawFn);
	uint8_t* found = nullptr;

	for (size_t i = 0; i + sizeof(MenuOff::kFooterPromptCall) + sizeof(uint32_t) <= length; ++i)
	{
		if (std::memcmp(drawFn + i, MenuOff::kFooterPromptCall, sizeof(MenuOff::kFooterPromptCall)) != 0)
			continue;

		if (found != nullptr)
			return nullptr;

		found = ImageScanner::CallTargetOf(drawFn + i + sizeof(MenuOff::kFooterPromptCall) - 1);
	}

	return found;
}

ChangeValueFn ChangeValueIn(uint8_t* updateInputFn, size_t length)
{
	constexpr size_t kCallAt = sizeof(MenuOff::kChangeValueCall) - 1;

	for (size_t i = 0; i + kCallAt + 5 <= length; ++i)
	{
		if (std::memcmp(updateInputFn + i, MenuOff::kChangeValueCall, sizeof(MenuOff::kChangeValueCall)) == 0)
			return reinterpret_cast<ChangeValueFn>(ImageScanner::CallTargetOf(updateInputFn + i + kCallAt));
	}

	return nullptr;
}

bool ResolveAnchors()
{
	const std::vector<uint8_t*> iniFns = ImageScanner::FunctionsReferencing(
		ImageScanner::FindString(MenuOff::kIniPathAnchor));

	for (uint8_t* loader : iniFns)
	{
		for (uint8_t* caller : ImageScanner::CallerFunctions(loader))
		{
			const size_t len = ImageScanner::FunctionLength(caller);
			uint8_t* pushFn = nullptr;
			uint8_t* reallocFn = nullptr;

			for (size_t i = 0; i + 11 <= len; ++i)
			{
				if (pushFn == nullptr &&
					std::memcmp(caller + i, MenuOff::kPushItemsCall, sizeof(MenuOff::kPushItemsCall)) == 0)
				{
					pushFn = ImageScanner::CallTargetOf(caller + i + sizeof(MenuOff::kPushItemsCall) - 1);
				}

				if (reallocFn == nullptr &&
					std::memcmp(caller + i, MenuOff::kVisibleReallocCall, sizeof(MenuOff::kVisibleReallocCall)) == 0)
				{
					reallocFn = ImageScanner::CallTargetOf(caller + i + sizeof(MenuOff::kVisibleReallocCall) - 1);
				}
			}

			if (pushFn != nullptr && reallocFn != nullptr)
			{
				g_anchors.buildFn = caller;
				g_anchors.pushItemFn = reinterpret_cast<MenuItems::Push_t>(pushFn);
				g_anchors.reallocFn = reinterpret_cast<ReallocateFn>(reallocFn);
				break;
			}
		}
		if (g_anchors.buildFn != nullptr)
			break;
	}

	const std::vector<uint8_t*> actionHits = ImageScanner::FindBytes(
		ImageScanner::Code(), MenuOff::kOnActionPattern, sizeof(MenuOff::kOnActionPattern));

	if (actionHits.size() == 1)
	{
		uint8_t* const onAction = ImageScanner::FunctionStart(actionHits.front());
		if (onAction != nullptr)
		{
			g_anchors.onActionFn = onAction;

			const size_t actionLen = ImageScanner::FunctionLength(onAction);
			for (size_t i = 0; i + 6 <= actionLen; ++i)
			{
				if (onAction[i] == 0x56 && onAction[i + 1] == 0xE8)
				{
					uint8_t* const target = ImageScanner::CallTargetOf(onAction + i + 1);
					if (target != nullptr &&
						ImageScanner::Contains(target, ImageScanner::FunctionLength(target),
							MenuOff::kCloseStateWrite, sizeof(MenuOff::kCloseStateWrite)))
					{
						g_anchors.closeFn = reinterpret_cast<CloseFn>(target);
						break;
					}
				}
			}

			const std::vector<uint8_t*> inputCallers = ImageScanner::CallerFunctions(onAction);
			if (inputCallers.size() == 1)
			{
				g_anchors.updateInputFn = inputCallers.front();

				const size_t inputLen = ImageScanner::FunctionLength(g_anchors.updateInputFn);
				if (MenuPad::Resolve(g_anchors.updateInputFn, inputLen))
					g_anchors.changeValueFn = ChangeValueIn(g_anchors.updateInputFn, inputLen);

				for (size_t i = 0; i + 8 <= inputLen; ++i)
				{
					if (g_anchors.moveCursorFn == nullptr &&
						std::memcmp(g_anchors.updateInputFn + i, MenuOff::kMoveCursorCall, sizeof(MenuOff::kMoveCursorCall)) == 0)
					{
						g_anchors.moveCursorFn = ImageScanner::CallTargetOf(g_anchors.updateInputFn + i + 3);
					}

					if (g_anchors.jumpCategoryFn == nullptr &&
						std::memcmp(g_anchors.updateInputFn + i, MenuOff::kJumpCategoryCall, sizeof(MenuOff::kJumpCategoryCall)) == 0)
					{
						uint8_t* const target = ImageScanner::CallTargetOf(g_anchors.updateInputFn + i + 3);
						if (target != nullptr && target != reinterpret_cast<uint8_t*>(g_anchors.closeFn))
							g_anchors.jumpCategoryFn = target;
					}
				}

				const std::vector<uint8_t*> updateCallers = ImageScanner::CallerFunctions(g_anchors.updateInputFn);
				if (updateCallers.size() == 1)
				{
					const uint8_t* const updateFn = updateCallers.front();
					const size_t updateLen = ImageScanner::FunctionLength(updateFn);
					for (size_t i = 0; i + 6 <= updateLen && i < 0x30; ++i)
					{
						if (std::memcmp(updateFn + i, MenuOff::kLoadEdiGlobal, sizeof(MenuOff::kLoadEdiGlobal)) == 0)
						{
							const uintptr_t addr = ImageScanner::ReadDword(updateFn + i + 2);
							if (ImageScanner::InData(addr))
							{
								g_anchors.instanceGlobal = addr;
								break;
							}
						}
					}
				}
			}
		}
	}

	if (g_anchors.instanceGlobal != 0)
	{
		uint8_t drawPat[12] = { MenuOff::kLoadEdiGlobal[0], MenuOff::kLoadEdiGlobal[1] };
		const auto inst32 = static_cast<uint32_t>(g_anchors.instanceGlobal);
		std::memcpy(drawPat + 2, &inst32, 4);
		std::memcpy(drawPat + 6, MenuOff::kDrawSubModalLoad, sizeof(MenuOff::kDrawSubModalLoad));

		const std::vector<uint8_t*> drawHits = ImageScanner::FindBytes(
			ImageScanner::Code(), drawPat, sizeof(drawPat));
		if (drawHits.size() == 1)
			g_anchors.drawFn = ImageScanner::FunctionStart(drawHits.front());
	}

	if (g_anchors.drawFn != nullptr)
		g_anchors.footerPromptFn = FooterPromptIn(g_anchors.drawFn);

	if (g_anchors.buildFn == nullptr || g_anchors.updateInputFn == nullptr ||
		g_anchors.onActionFn == nullptr || g_anchors.pushItemFn == nullptr ||
		g_anchors.reallocFn == nullptr)
	{
		LOG("TrainingMenu: incomplete anchors (build=%p input=%p action=%p push=%p realloc=%p close=%p)",
			g_anchors.buildFn, g_anchors.updateInputFn, g_anchors.onActionFn,
			reinterpret_cast<void*>(g_anchors.pushItemFn),
			reinterpret_cast<void*>(g_anchors.reallocFn),
			reinterpret_cast<void*>(g_anchors.closeFn));
		return false;
	}

	Anchors::Record("TrainingMenu build", reinterpret_cast<uintptr_t>(g_anchors.buildFn), "native training menu sections");
	Anchors::Record("TrainingMenu input", reinterpret_cast<uintptr_t>(g_anchors.updateInputFn), "native training menu sync");
	Anchors::Record("TrainingMenu action", reinterpret_cast<uintptr_t>(g_anchors.onActionFn), "native training menu actions");
	if (g_anchors.drawFn != nullptr)
		Anchors::Record("TrainingMenu draw", reinterpret_cast<uintptr_t>(g_anchors.drawFn), "horizontal training menu");
	if (g_anchors.footerPromptFn != nullptr)
		Anchors::Record("TrainingMenu footer", reinterpret_cast<uintptr_t>(g_anchors.footerPromptFn), "horizontal training menu prompts");
	else
		LOG("TrainingMenu: footer prompt call not found, the horizontal menu draws without prompts");
	return true;
}

}

bool TrainingMenu::RegisterPage(IClient* client)
{
	if (client == nullptr)
		return false;

	for (int i = 0; i < g_clientCount; ++i)
	{
		if (g_clients[i] == client)
			return true;
	}

	if (g_clientCount >= kMaxClients)
		return false;

	g_clients[g_clientCount++] = client;
	return true;
}

bool TrainingMenu::Install(IClient* client)
{
	if (!RegisterPage(client))
		return false;

	if (g_installed)
		return true;

	if (!ImageScanner::Initialize() || !ResolveAnchors())
	{
		sprintf_s(g_status, "training menu anchors unavailable in this game version");
		return false;
	}

	g_snapshot = std::make_unique<HorizontalSnapshot>();

	if (!GameText::Initialize())
		LOG("TrainingMenu: game text tables not found, menu words show their raw tags");

	bool ok = HookManager::CreateAndEnableHook(g_anchors.updateInputFn,
		reinterpret_cast<void*>(&HookedUpdateInput),
		reinterpret_cast<void**>(&g_updateInputOriginal), "TrainingMenu::UpdateInput");

	ok = ok && HookManager::CreateAndEnableHook(g_anchors.onActionFn,
		reinterpret_cast<void*>(&HookedOnAction),
		reinterpret_cast<void**>(&g_onActionOriginal), "TrainingMenu::OnAction");

	ok = ok && HookManager::CreateAndEnableHook(g_anchors.buildFn,
		reinterpret_cast<void*>(&HookedBuild),
		reinterpret_cast<void**>(&g_buildOriginal), "TrainingMenu::Build");

	if (!ok)
	{
		sprintf_s(g_status, "could not hook training menu");
		return false;
	}

	if (g_anchors.drawFn != nullptr && g_anchors.moveCursorFn != nullptr && g_anchors.jumpCategoryFn != nullptr)
	{
		HookManager::CreateAndEnableHook(g_anchors.moveCursorFn,
			reinterpret_cast<void*>(&HookedMoveCursor),
			reinterpret_cast<void**>(&g_moveCursorOriginal), "TrainingMenu::MoveCursor");
		HookManager::CreateAndEnableHook(g_anchors.jumpCategoryFn,
			reinterpret_cast<void*>(&HookedJumpCategory),
			reinterpret_cast<void**>(&g_jumpCategoryOriginal), "TrainingMenu::JumpCategory");
		HookManager::CreateAndEnableHook(g_anchors.drawFn,
			reinterpret_cast<void*>(&HookedDraw),
			reinterpret_cast<void**>(&g_drawOriginal), "TrainingMenu::Draw");
	}

	g_installed = true;
	sprintf_s(g_status, "waiting for training menu");
	LOG("TrainingMenu: ready (build=%p input=%p action=%p draw=%p move=%p jump=%p change=%p)",
		g_anchors.buildFn, g_anchors.updateInputFn, g_anchors.onActionFn,
		g_anchors.drawFn, g_anchors.moveCursorFn, g_anchors.jumpCategoryFn,
		reinterpret_cast<void*>(g_anchors.changeValueFn));
	return true;
}

int TrainingMenu::GetValue(int id)
{
	const MenuItem* const item = FindList(g_menu, id);
	return item == nullptr ? kNoValue : item->current;
}

bool TrainingMenu::SetValue(int id, int value)
{
	MenuItem* const item = FindList(g_menu, id);
	if (item == nullptr || value < 0 || value >= ChoiceCount(*item))
		return false;

	item->current = value;
	return true;
}

int TrainingMenu::GetChoiceId(int id)
{
	const MenuItem* const item = FindList(g_menu, id);
	if (item == nullptr || item->current < 0 || item->current >= ChoiceCount(*item))
		return kNoValue;

	const MenuItem* const choice = item->choicesBegin[item->current];
	return choice == nullptr ? kNoValue : choice->id;
}

bool TrainingMenu::SetChoiceId(int id, int choiceId)
{
	const MenuItem* const item = FindList(g_menu, id);
	return item != nullptr && SetValue(id, MenuItems::ChoiceIndexOf(*item, choiceId));
}

bool TrainingMenu::SetItemColour(int id, uint32_t colour)
{
	MenuItem* const item = FindItem(g_menu, id);
	if (item == nullptr)
		return false;

	item->colour = colour;
	return true;
}

bool TrainingMenu::SetItemWord(int id, const char* word)
{
	if (word == nullptr)
		return false;

	MenuItem* const item = FindItem(g_menu, id);
	if (item == nullptr || item->word == nullptr)
		return false;

	const size_t nextLength = std::strlen(word);
	const size_t currentLength = std::strlen(item->word);
	if (nextLength > currentLength)
		return false;

	return TryWriteMemory(const_cast<char*>(item->word), word, nextLength + 1);
}

bool TrainingMenu::Close(int actionId)
{
	if (g_menu == nullptr || g_anchors.closeFn == nullptr)
		return false;

	g_anchors.closeFn(g_menu, nullptr, actionId);
	return true;
}

bool TrainingMenu::ShouldDrawHorizontalOverlay()
{
	if (g_settings.streamerMode || !g_installed || !g_settings.horizontalMainMenu ||
		!g_horizontalActive.load(std::memory_order_acquire))
	{
		return false;
	}

	return IsActive();
}

void TrainingMenu::DrawHorizontalOverlay()
{
	if (!ShouldDrawHorizontalOverlay())
		return;

	std::lock_guard<std::mutex> lock(g_snapMutex);
	const HorizontalSnapshot& snap = *g_snapshot;

	if (!snap.active || snap.rowCount <= 0)
		return;

	const ImGuiIO& io = ImGui::GetIO();
	const float screenW = io.DisplaySize.x;
	const float screenH = io.DisplaySize.y;
	if (screenW <= 0.0f || screenH <= 0.0f)
		return;

	const float sx = screenW / 1280.0f;
	const float sy = screenH / 720.0f;
	const float s = sx < sy ? sx : sy;

	ImDrawList* const draw = ImGui::GetBackgroundDrawList();
	ImFont* const font = ImGui::GetFont();

	// 1. Main translucent midnight-blue backdrop matching UNI2's layout in MBTL's palette.
	const float topY = 48.0f * sy;
	const float titleH = 38.0f * sy;
	const float headerH = 54.0f * sy;
	const float infoY = 602.0f * sy;
	const float infoH = 82.0f * sy;

	draw->AddRectFilledMultiColor(
		ImVec2(0.0f, topY + titleH),
		ImVec2(screenW, infoY),
		IM_COL32(8, 16, 36, 224),
		IM_COL32(8, 16, 36, 224),
		IM_COL32(12, 24, 52, 232),
		IM_COL32(12, 24, 52, 232));

	// 2. Top "TRAINING MENU" bar (lunar silver-blue header strip).
	draw->AddRectFilledMultiColor(
		ImVec2(0.0f, topY),
		ImVec2(screenW, topY + titleH),
		IM_COL32(20, 44, 88, 246),
		IM_COL32(28, 62, 122, 246),
		IM_COL32(14, 30, 62, 246),
		IM_COL32(20, 44, 88, 246));
	draw->AddLine(ImVec2(0.0f, topY), ImVec2(screenW, topY), IM_COL32(118, 206, 255, 220), 1.5f * s);
	draw->AddLine(ImVec2(0.0f, topY + titleH), ImVec2(screenW, topY + titleH), IM_COL32(78, 168, 248, 200), 1.5f * s);

	const char* titleText = "TRAINING MENU";
	const float titleFont = 22.0f * s;
	const ImVec2 titleSz = font->CalcTextSizeA(titleFont, FLT_MAX, 0.0f, titleText);
	const float centerX = screenW * 0.5f;

	DrawDiamond(draw, centerX - titleSz.x * 0.5f - 14.0f * sx, topY + titleH * 0.5f, 5.5f * s,
		IM_COL32(112, 214, 255, 255), IM_COL32(255, 255, 255, 230));
	draw->AddText(font, titleFont,
		ImVec2(centerX - titleSz.x * 0.5f, topY + (titleH - titleSz.y) * 0.5f),
		IM_COL32(244, 250, 255, 255), titleText);

	// 3. Horizontal page selector strip: [LB]  Page Title  [RB] + diamond page dots.
	const float pageBarY = topY + titleH;
	draw->AddRectFilled(
		ImVec2(0.0f, pageBarY),
		ImVec2(screenW, pageBarY + headerH),
		IM_COL32(12, 26, 56, 220));
	draw->AddLine(
		ImVec2(0.0f, pageBarY + headerH),
		ImVec2(screenW, pageBarY + headerH),
		IM_COL32(58, 126, 208, 165), 1.0f * s);

	const char* pageTitle = (snap.activePage >= 0 && snap.activePage < snap.pageCount)
		? snap.pageTitles[snap.activePage] : "Training";
	const float pageFont = 19.0f * s;
	const ImVec2 pageSz = font->CalcTextSizeA(pageFont, FLT_MAX, 0.0f, pageTitle);
	draw->AddText(font, pageFont,
		ImVec2(centerX - pageSz.x * 0.5f, pageBarY + 7.0f * sy),
		IM_COL32(236, 246, 255, 255), pageTitle);

	// LB / RB badges flanking the page title (also clickable with mouse).
	const float pillPad = 10.0f * sx;
	const float pillMinW = 42.0f * sx;
	const float pillH = 22.0f * sy;
	const float pillY = pageBarY + 7.0f * sy;
	const float pillGap = 185.0f * sx;
	const float pillFont = 13.5f * s;
	const ImVec2 mouse = io.MousePos;
	const bool mouseClick = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.WantCaptureMouse;

	auto drawPagePill = [&](int delta)
	{
		char txt[48] = {};
		ButtonPrompts::PageKeyLabel(delta, txt, sizeof(txt));
		const ImVec2 ps = font->CalcTextSizeA(pillFont, FLT_MAX, 0.0f, txt);
		const float pillW = ps.x + pillPad * 2.0f > pillMinW ? ps.x + pillPad * 2.0f : pillMinW;
		const float px = delta < 0 ? centerX - pillGap - pillW : centerX + pillGap;
		const bool hov = !io.WantCaptureMouse &&
			mouse.x >= px && mouse.x <= px + pillW && mouse.y >= pillY && mouse.y <= pillY + pillH;
		draw->AddRectFilled(ImVec2(px, pillY), ImVec2(px + pillW, pillY + pillH),
			hov ? IM_COL32(34, 96, 186, 245) : IM_COL32(18, 44, 92, 230), 3.0f * s);
		draw->AddRect(ImVec2(px, pillY), ImVec2(px + pillW, pillY + pillH),
			hov ? IM_COL32(138, 224, 255, 255) : IM_COL32(84, 162, 238, 200), 3.0f * s, 1.1f * s);
		draw->AddText(font, pillFont,
			ImVec2(px + (pillW - ps.x) * 0.5f, pillY + (pillH - ps.y) * 0.5f),
			IM_COL32(240, 248, 255, 255), txt);
		if (hov && mouseClick)
			g_pendingPageDelta.store(delta, std::memory_order_release);
	};

	drawPagePill(-1);
	drawPagePill(1);

	// Diamond page dots centered under the page title (matching UNI2's exact indicator row).
	const float dotGap = 18.0f * sx;
	const float dotStartX = centerX - static_cast<float>(snap.pageCount - 1) * dotGap * 0.5f;
	const float dotY = pageBarY + headerH - 12.0f * sy;
	for (int p = 0; p < snap.pageCount; ++p)
	{
		const float dx = dotStartX + static_cast<float>(p) * dotGap;
		const bool active = (p == snap.activePage);
		DrawDiamond(draw, dx, dotY,
			active ? 5.2f * s : 3.8f * s,
			active ? IM_COL32(68, 198, 255, 255) : IM_COL32(72, 102, 144, 180),
			active ? IM_COL32(255, 255, 255, 245) : IM_COL32(140, 174, 214, 165));
	}

	// 4. Centered item table with smooth scroll if a page has more than kMaxVisibleRows items.
	if (g_lastScrollPage != snap.activePage)
	{
		g_lastScrollPage = snap.activePage;
		g_viewScroll = 0;
	}

	if (snap.selectedRow < g_viewScroll)
		g_viewScroll = snap.selectedRow;
	else if (snap.selectedRow >= g_viewScroll + kMaxVisibleRows)
		g_viewScroll = snap.selectedRow - kMaxVisibleRows + 1;

	const int maxScroll = snap.rowCount > kMaxVisibleRows ? snap.rowCount - kMaxVisibleRows : 0;
	if (g_viewScroll > maxScroll)
		g_viewScroll = maxScroll;
	if (g_viewScroll < 0)
		g_viewScroll = 0;

	const float tableW = 940.0f * sx;
	const float tableX = centerX - tableW * 0.5f;
	const float listTopY = pageBarY + headerH + 18.0f * sy;
	const float rowPitch = 41.0f * sy;
	const float rowH = 34.0f * sy;
	const float labelX = tableX + 54.0f * sx;
	const float valCenterX = tableX + tableW * 0.72f;
	const float barW = 280.0f * sx;
	const float rowFont = 17.5f * s;
	const float delayRight = tableX + tableW - 22.0f * sx;

	const int visibleEnd = (g_viewScroll + kMaxVisibleRows < snap.rowCount)
		? g_viewScroll + kMaxVisibleRows : snap.rowCount;

	for (int r = g_viewScroll; r < visibleEnd; ++r)
	{
		const RowSnapshot& row = snap.rows[r];
		const float y = listTopY + static_cast<float>(r - g_viewScroll) * rowPitch;
		const bool selected = (r == snap.selectedRow);

		if (selected)
		{
			// Luminous MBTL cobalt-to-cyan selection bar (MBTL counterpart to UNI2's crimson bar).
			draw->AddRectFilledMultiColor(
				ImVec2(tableX, y),
				ImVec2(tableX + tableW, y + rowH),
				IM_COL32(20, 82, 178, 245),
				IM_COL32(36, 134, 232, 245),
				IM_COL32(14, 58, 136, 245),
				IM_COL32(24, 98, 198, 245));
			draw->AddRect(
				ImVec2(tableX, y),
				ImVec2(tableX + tableW, y + rowH),
				IM_COL32(132, 220, 255, 245), 2.0f * s, 1.4f * s);
		}
		else
		{
			draw->AddLine(
				ImVec2(tableX + 20.0f * sx, y + rowH + 2.0f * sy),
				ImVec2(tableX + tableW - 20.0f * sx, y + rowH + 2.0f * sy),
				IM_COL32(52, 86, 138, 70), 1.0f * s);
		}

		ImU32 labelCol = ArgbToImU32(row.colour);
		if (selected)
			labelCol = IM_COL32(255, 255, 255, 255);
		else if (row.type == MenuOff::kItemTypeAction && row.colour == MenuOff::kDefaultColour)
			labelCol = IM_COL32(118, 218, 255, 255);

		const ImVec2 wordSz = font->CalcTextSizeA(rowFont, FLT_MAX, 0.0f, row.word);
		draw->AddText(font, rowFont,
			ImVec2(labelX, y + (rowH - wordSz.y) * 0.5f - 2.0f * sy),
			labelCol, row.word);

		if (row.marked)
			DrawCheck(draw, labelX - 32.0f * sx, y + rowH * 0.5f - 2.0f * sy, s, row.marks.checked);

		if (row.marks.delay[0] != '\0')
		{
			const ImVec2 delaySz = font->CalcTextSizeA(rowFont, FLT_MAX, 0.0f, row.marks.delay);
			const ImVec2 at(delayRight - delaySz.x, y + (rowH - delaySz.y) * 0.5f - 2.0f * sy);
			const float pad = 5.0f * s;

			if (row.editing)
			{
				draw->AddRectFilled(ImVec2(at.x - pad, y + pad * 0.5f), ImVec2(delayRight + pad, y + rowH - pad * 0.5f),
					IM_COL32(236, 246, 255, 255), 2.0f * s);
			}

			draw->AddText(font, rowFont, at, row.editing ? IM_COL32(14, 58, 136, 255) : labelCol, row.marks.delay);
		}

		const bool isList = row.type == MenuOff::kItemTypeList || row.type == MenuOff::kItemTypeListAlt;
		const bool isGauge = row.type == MenuOff::kItemTypeGauge;

		if ((isList || isGauge) && row.value[0] != '\0')
		{
			char valBuf[112] = {};
			sprintf_s(valBuf, "<  %s  >", row.value);
			const float valRoom = (tableX + tableW - valCenterX - (row.marks.delay[0] != '\0' ? 80.0f : 12.0f) * sx) * 2.0f;
			const ImVec2 fullSz = font->CalcTextSizeA(rowFont, FLT_MAX, 0.0f, valBuf);
			const float valFont = fullSz.x > valRoom ? rowFont * valRoom / fullSz.x : rowFont;
			const ImVec2 valSz = font->CalcTextSizeA(valFont, FLT_MAX, 0.0f, valBuf);

			const ImU32 valCol = selected
				? IM_COL32(255, 255, 255, 255)
				: (row.current != 0 ? IM_COL32(118, 218, 255, 255) : IM_COL32(218, 232, 248, 235));

			draw->AddText(font, valFont,
				ImVec2(valCenterX - valSz.x * 0.5f, y + 3.0f * sy),
				valCol, valBuf);

			// Segmented choice bar / gauge bar under the value (matching UNI2's exact signature bar!).
			const float barX = valCenterX - barW * 0.5f;
			const float barY = y + rowH - 5.5f * sy;
			const float barH = 3.0f * sy;

			if (isList && row.choiceCount > 1)
			{
				const int segs = row.choiceCount <= 28 ? row.choiceCount : 28;
				const float gap = 2.0f * sx;
				const float segW = (barW - gap * static_cast<float>(segs - 1)) / static_cast<float>(segs);
				const int activeSeg = row.choiceCount <= 28
					? row.current
					: (row.current * segs) / row.choiceCount;

				for (int k = 0; k < segs; ++k)
				{
					const float x0 = barX + static_cast<float>(k) * (segW + gap);
					const ImU32 segCol = (k == activeSeg)
						? IM_COL32(106, 224, 255, 255)
						: IM_COL32(82, 108, 148, 170);
					draw->AddRectFilled(ImVec2(x0, barY), ImVec2(x0 + segW, barY + barH), segCol);
				}
			}
			else if (isGauge && row.maximum > 0)
			{
				float frac = static_cast<float>(row.current) / static_cast<float>(row.maximum);
				if (frac < 0.0f) frac = 0.0f;
				if (frac > 1.0f) frac = 1.0f;
				draw->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH), IM_COL32(76, 104, 144, 175));
				draw->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW * frac, barY + barH), IM_COL32(106, 224, 255, 255));
			}
		}
	}

	// Scroll hints when page has more than kMaxVisibleRows items.
	if (g_viewScroll > 0)
	{
		draw->AddTriangleFilled(
			ImVec2(centerX, listTopY - 11.0f * sy),
			ImVec2(centerX - 7.0f * s, listTopY - 4.0f * sy),
			ImVec2(centerX + 7.0f * s, listTopY - 4.0f * sy),
			IM_COL32(112, 212, 255, 220));
	}
	if (visibleEnd < snap.rowCount)
	{
		const float botY = listTopY + static_cast<float>(kMaxVisibleRows) * rowPitch + 2.0f * sy;
		draw->AddTriangleFilled(
			ImVec2(centerX, botY + 7.0f * sy),
			ImVec2(centerX - 7.0f * s, botY),
			ImVec2(centerX + 7.0f * s, botY),
			IM_COL32(112, 212, 255, 220));
	}

	// 5. Bottom INFORMATION box (matching UNI2's exact layout with MBTL's bright cyan-blue vertical bar).
	draw->AddRectFilled(
		ImVec2(0.0f, infoY),
		ImVec2(screenW, infoY + infoH),
		IM_COL32(6, 12, 28, 240));
	draw->AddLine(ImVec2(0.0f, infoY), ImVec2(screenW, infoY), IM_COL32(72, 158, 240, 195), 1.4f * s);

	const float infoFont = 15.0f * s;
	draw->AddText(font, infoFont,
		ImVec2(66.0f * sx, infoY + 14.0f * sy),
		IM_COL32(138, 172, 214, 220), "INFORMATION");

	draw->AddRectFilled(
		ImVec2(174.0f * sx, infoY + 10.0f * sy),
		ImVec2(177.0f * sx, infoY + infoH - 12.0f * sy),
		IM_COL32(72, 186, 255, 255));

	const char* infoText = (snap.selectedRow >= 0 && snap.selectedRow < snap.rowCount)
		? snap.rows[snap.selectedRow].info : "";
	draw->AddText(font, 16.5f * s,
		ImVec2(192.0f * sx, infoY + 14.0f * sy),
		IM_COL32(236, 246, 255, 255), infoText, nullptr, screenW - 230.0f * sx);

	snap.picker.Draw(draw, screenW, screenH);
}

bool TrainingMenu::IsActive()
{
	const DWORD last = g_lastUpdate.load(std::memory_order_acquire);
	return last != 0 && GetTickCount() - last < kActiveMs;
}

const char* TrainingMenu::StatusText()
{
	return g_status;
}
