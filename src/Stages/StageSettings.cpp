#include "Stages/StageSettings.h"

#include "Core/IniStore.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Stages/StageLibrary.h"

#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <tuple>

namespace {

using Place = std::tuple<int, std::string, std::string>;

constexpr const char* kBaseFolder = "\\base";
constexpr const char* kLeaf = "\\settings.ini";
constexpr DWORD kValueBytes = 256;
constexpr int kSettleFrames = 30;

std::mutex g_lock;
std::map<Place, std::string> g_waiting;
std::set<int> g_stored;
int g_quietFrames = 0;

std::string FolderOf(int number)
{
	if (StageLibrary::Installed(number))
		return StageLibrary::FolderOf(number);

	char leaf[16] = {};
	sprintf_s(leaf, "\\bg%03d", number);

	return StageLibrary::Root() + kBaseFolder + leaf;
}

void Store(const Place& place, const std::string& value)
{
	const int number = std::get<0>(place);
	const std::string path = StageSettings::PathOf(number);

	if (!value.empty())
	{
		CreateDirectoryTree(FolderOf(number));
		g_stored.insert(number);
	}

	if (!Ini::Write(std::get<1>(place).c_str(), std::get<2>(place).c_str(), value.empty() ? nullptr : value.c_str(), path.c_str()) &&
		!value.empty())
	{
		LOG("StageSettings: %s could not be written", path.c_str());
	}
}

void StoreWaiting()
{
	for (const auto& waiting : g_waiting)
		Store(waiting.first, waiting.second);

	if (!g_waiting.empty())
		LOG("StageSettings: %u value(s) saved", static_cast<unsigned>(g_waiting.size()));

	g_waiting.clear();
}

}

std::string StageSettings::PathOf(int number)
{
	return FolderOf(number) + kLeaf;
}

// Ini::Write reaches the disk a moment later, so a stage's first edit has no file yet when the game reads its list again.
bool StageSettings::Exists(int number)
{
	std::lock_guard<std::mutex> guard(g_lock);

	if (g_stored.count(number) != 0)
		return true;

	return GetFileAttributesA(PathOf(number).c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string StageSettings::Read(int number, const char* section, const char* key)
{
	std::lock_guard<std::mutex> guard(g_lock);
	const auto waiting = g_waiting.find(Place(number, section, key));

	if (waiting != g_waiting.end())
		return waiting->second;

	char value[kValueBytes] = {};
	Ini::GetString(section, key, "", value, kValueBytes, PathOf(number).c_str());

	return value;
}

void StageSettings::Write(int number, const char* section, const char* key, const std::string& value)
{
	std::lock_guard<std::mutex> guard(g_lock);

	g_waiting[Place(number, section, key)] = value;
	g_quietFrames = 0;
}

void StageSettings::Update()
{
	std::lock_guard<std::mutex> guard(g_lock);

	if (g_waiting.empty() || ++g_quietFrames < kSettleFrames)
		return;

	StoreWaiting();
}

void StageSettings::Flush()
{
	std::lock_guard<std::mutex> guard(g_lock);
	StoreWaiting();
}
