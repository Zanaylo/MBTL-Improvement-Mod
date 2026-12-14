#include "Game/Menus/TrainingPageOrder.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>

namespace {

constexpr char kSeparator = '|';
constexpr char kNameSeparator = '=';
constexpr const char* kSection = "Menu";
constexpr const char* kSettingKey = "TrainingPageOrder";
constexpr const char* kPagesKey = "TrainingPages";
constexpr int kNotFound = -1;

constexpr TrainingPageOrder::Page kDefaultPages[] = {
	{ "<GR_NM_TrainingBasics>", "Training Basics" },
	{ "<GR_NM_EasySelect>", "Quick Select" },
	{ "<GR_NM_Gauges>", "Gauges" },
	{ "<GR_NM_CharaGauges>", "Character Settings" },
	{ "<GR_NM_EnemyBasics>", "Enemy Basics" },
	{ "<GR_NM_DummyEnemy>", "Dummy Enemy" },
	{ "<GR_NM_EnemyQuickRecovery>", "Enemy Recovery" },
	{ "<GR_NM_TrainingDisplay>", "Training Display" },
	{ "Improvement Mod", "Improvement Mod" },
	{ "Save States", "Save States" },
};

std::mutex g_mutex;
TrainingPageOrder::Page g_gamePages[TrainingPageOrder::kMaxPages] = {};
int g_gamePageCount = 0;
std::atomic<bool> g_requested{ false };
bool g_loadedRemembered = false;

void CopyField(const std::string& from, size_t start, size_t end, char* out)
{
	const size_t length = end - start < TrainingPageOrder::kTextSize ? end - start : TrainingPageOrder::kTextSize - 1;
	from.copy(out, length, start);
	out[length] = '\0';
}

void LoadRememberedLocked()
{
	if (g_loadedRemembered)
		return;

	g_loadedRemembered = true;
	if (g_gamePageCount > 0)
		return;

	const std::string& saved = g_settings.trainingPages;
	size_t start = 0;
	while (start < saved.size() && g_gamePageCount < TrainingPageOrder::kMaxPages)
	{
		size_t end = saved.find(kSeparator, start);
		if (end == std::string::npos)
			end = saved.size();

		const size_t split = saved.find(kNameSeparator, start);
		if (split != std::string::npos && split > start && split < end)
		{
			TrainingPageOrder::Page& page = g_gamePages[g_gamePageCount++];
			CopyField(saved, start, split, page.key);
			CopyField(saved, split + 1, end, page.name);
		}

		start = end + 1;
	}

	if (g_gamePageCount == 0)
	{
		constexpr int kDefaultCount = static_cast<int>(sizeof(kDefaultPages) / sizeof(kDefaultPages[0]));
		g_gamePageCount = kDefaultCount < TrainingPageOrder::kMaxPages ? kDefaultCount : TrainingPageOrder::kMaxPages;
		std::memcpy(g_gamePages, kDefaultPages, sizeof(TrainingPageOrder::Page) * g_gamePageCount);
	}
}

std::string SerializeLocked()
{
	std::string saved;
	for (int i = 0; i < g_gamePageCount; ++i)
	{
		if (i > 0)
			saved += kSeparator;

		saved += g_gamePages[i].key;
		saved += kNameSeparator;
		saved += g_gamePages[i].name;
	}

	return saved;
}

int ConfiguredPosition(const char* key)
{
	const std::string& order = g_settings.trainingPageOrder;
	const size_t keyLength = std::strlen(key);
	size_t start = 0;
	int position = 0;

	while (start <= order.size())
	{
		size_t end = order.find(kSeparator, start);
		if (end == std::string::npos)
			end = order.size();

		if (end - start == keyLength && order.compare(start, keyLength, key) == 0)
			return position;

		start = end + 1;
		++position;
	}

	return kNotFound;
}

int GamePosition(const char* key)
{
	for (int i = 0; i < g_gamePageCount; ++i)
	{
		if (std::strcmp(g_gamePages[i].key, key) == 0)
			return i;
	}

	return kNotFound;
}

int Rank(const char* key, int currentIndex)
{
	const int configured = ConfiguredPosition(key);
	if (configured != kNotFound)
		return configured;

	const int game = GamePosition(key);
	const int unlisted = TrainingPageOrder::kMaxPages * 2;
	return game != kNotFound ? unlisted + game : unlisted * 2 + currentIndex;
}

int ArrangeLocked(const TrainingPageOrder::Page* current, int count, int* order)
{
	int ranks[TrainingPageOrder::kMaxPages] = {};
	const int pages = count < TrainingPageOrder::kMaxPages ? count : TrainingPageOrder::kMaxPages;

	for (int i = 0; i < pages; ++i)
	{
		ranks[i] = Rank(current[i].key, i);
		order[i] = i;

		for (int j = i; j > 0 && ranks[order[j - 1]] > ranks[order[j]]; --j)
		{
			const int swapped = order[j - 1];
			order[j - 1] = order[j];
			order[j] = swapped;
		}
	}

	return pages;
}

int CopyLocked(TrainingPageOrder::Page* out, int capacity)
{
	LoadRememberedLocked();

	int order[TrainingPageOrder::kMaxPages] = {};
	const int pages = ArrangeLocked(g_gamePages, g_gamePageCount, order);
	const int copied = pages < capacity ? pages : capacity;

	for (int i = 0; i < copied; ++i)
		out[i] = g_gamePages[order[i]];

	return copied;
}

void SaveLocked(const std::string& order)
{
	g_settings.trainingPageOrder = order;
	Settings::SaveString(kSection, kSettingKey, order.c_str());
	g_requested.store(true, std::memory_order_release);
}

}

void TrainingPageOrder::Remember(const Page* gamePages, int count)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	g_loadedRemembered = true;
	g_gamePageCount = count < kMaxPages ? count : kMaxPages;
	std::memcpy(g_gamePages, gamePages, sizeof(Page) * g_gamePageCount);

	const std::string saved = SerializeLocked();
	if (saved == g_settings.trainingPages)
		return;

	g_settings.trainingPages = saved;
	Settings::SaveString(kSection, kPagesKey, saved.c_str());
}

int TrainingPageOrder::Arrange(const Page* current, int count, int* order)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return ArrangeLocked(current, count, order);
}

int TrainingPageOrder::Copy(Page* out, int capacity)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return CopyLocked(out, capacity);
}

void TrainingPageOrder::Move(int from, int to)
{
	std::lock_guard<std::mutex> lock(g_mutex);

	Page pages[kMaxPages] = {};
	const int count = CopyLocked(pages, kMaxPages);
	if (from < 0 || from >= count || to < 0 || to >= count || from == to)
		return;

	const Page moved = pages[from];
	const int step = to > from ? 1 : -1;
	for (int i = from; i != to; i += step)
		pages[i] = pages[i + step];
	pages[to] = moved;

	std::string order;
	for (int i = 0; i < count; ++i)
	{
		if (i > 0)
			order += kSeparator;
		order += pages[i].key;
	}

	SaveLocked(order);
}

void TrainingPageOrder::Reset()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	SaveLocked(std::string());
}

bool TrainingPageOrder::TakeRequest()
{
	return g_requested.exchange(false, std::memory_order_acq_rel);
}
