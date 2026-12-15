#include "Music/BgmVolume.h"

#include "Core/IniStore.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Hooks/HookManager.h"
#include "Music/BgmLibrary.h"
#include "Music/BgmTable.h"

#include <Windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace {

namespace Music = GameOffsets::Music;

using SetBgmVolume_t = void(__fastcall*)(int, int);

constexpr const char* kSection = "Volume";
constexpr size_t kSectionBytes = 8192;

SetBgmVolume_t oSetBgmVolume = nullptr;
bool g_hooked = false;

std::map<std::string, int> g_picks;
SRWLOCK g_picksLock = SRWLOCK_INIT;
int g_original[BgmTable::kMaxSlotCount] = {};
bool g_written[BgmTable::kMaxSlotCount] = {};
volatile long g_currentSlot = BgmTable::kNoTrack;
volatile long g_currentId = BgmTable::kNoTrack;

std::string IniPath()
{
	return GetModRootPath("bgm.ini");
}

int Clamp(int percent)
{
	if (percent < 0)
		return 0;

	if (percent > BgmVolume::kFullPercent)
		return BgmVolume::kFullPercent;

	return percent;
}

bool FindPick(int id, int& out)
{
	const std::string key = BgmLibrary::RefKey(id);

	AcquireSRWLockShared(&g_picksLock);
	const std::map<std::string, int>::const_iterator found = g_picks.find(key);
	const bool known = found != g_picks.end();

	if (known)
		out = found->second;

	ReleaseSRWLockShared(&g_picksLock);
	return known;
}

int IdPlayingIn(int slot)
{
	return slot == static_cast<int>(g_currentSlot) ? static_cast<int>(g_currentId) : slot;
}

bool Wanted(int slot, int& out)
{
	if (!BgmTable::IsValidId(slot))
		return false;

	int percent = BgmVolume::kFullPercent;

	if (FindPick(IdPlayingIn(slot), percent))
	{
		out = BgmVolume::EngineValue(percent);
		return true;
	}

	if (!g_written[slot])
		return false;

	out = g_original[slot];
	return true;
}

void __fastcall HookedSetBgmVolume(int base, int track)
{
	int wanted = Music::kFullVolume;

	if (track != Music::kFullVolume || !Wanted(BgmTable::CurrentId(), wanted))
	{
		oSetBgmVolume(base, track);
		return;
	}

	BgmTable::SetTrackVolume(wanted);
	oSetBgmVolume(base, wanted);
}

}

void BgmVolume::Install(uint8_t* setVolume)
{
	if (setVolume == nullptr)
	{
		LOG("BgmVolume: SetBgmVolume was not found, so a volume set in the options brings a quieter track back to "
			"full until the next track");
		return;
	}

	g_hooked = HookManager::CreateHook(setVolume, reinterpret_cast<void*>(&HookedSetBgmVolume),
		reinterpret_cast<void**>(&oSetBgmVolume), "SetBgmVolume");

	if (g_hooked)
		return;

	oSetBgmVolume = reinterpret_cast<SetBgmVolume_t>(setVolume);
	LOG("BgmVolume: SetBgmVolume could not be hooked, so a volume set in the options resets a quieter track");
}

bool BgmVolume::IsHooked()
{
	return g_hooked;
}

void BgmVolume::Load()
{
	std::map<std::string, int> picks;

	for (int slot = 0; slot < BgmTable::kMaxSlotCount; ++slot)
	{
		g_original[slot] = Music::kFullVolume;
		g_written[slot] = false;
	}

	char section[kSectionBytes] = {};
	const DWORD read = Ini::GetSection(kSection, section, sizeof(section), IniPath().c_str());

	for (const char* entry = section; read != 0 && *entry != '\0'; entry += strlen(entry) + 1)
	{
		const char* const separator = strchr(entry, '=');

		if (separator == nullptr || separator == entry)
			continue;

		picks[std::string(entry, separator)] = Clamp(atoi(separator + 1));
	}

	AcquireSRWLockExclusive(&g_picksLock);
	g_picks.swap(picks);
	ReleaseSRWLockExclusive(&g_picksLock);

	LOG("BgmVolume: %d track(s) with a custom volume", CustomCount());
}

void BgmVolume::Save()
{
	const std::string path = IniPath();
	Ini::Write(kSection, nullptr, nullptr, path.c_str());

	AcquireSRWLockShared(&g_picksLock);
	const std::map<std::string, int> picks = g_picks;
	ReleaseSRWLockShared(&g_picksLock);

	for (const std::pair<const std::string, int>& pick : picks)
	{
		char value[16] = {};
		sprintf_s(value, "%d", pick.second);
		Ini::Write(kSection, pick.first.c_str(), value, path.c_str());
	}
}

int BgmVolume::Get(int id)
{
	int percent = kFullPercent;
	FindPick(id, percent);
	return percent;
}

void BgmVolume::Set(int id, int percent)
{
	const std::string key = BgmLibrary::RefKey(id);

	if (key.empty())
		return;

	const int wanted = Clamp(percent);

	AcquireSRWLockExclusive(&g_picksLock);

	if (wanted == kFullPercent)
		g_picks.erase(key);
	else
		g_picks[key] = wanted;

	ReleaseSRWLockExclusive(&g_picksLock);
}

bool BgmVolume::IsCustom(int id)
{
	int percent = kFullPercent;
	return FindPick(id, percent);
}

int BgmVolume::CustomCount()
{
	AcquireSRWLockShared(&g_picksLock);
	const int count = static_cast<int>(g_picks.size());
	ReleaseSRWLockShared(&g_picksLock);
	return count;
}

void BgmVolume::ResetAll()
{
	AcquireSRWLockExclusive(&g_picksLock);
	g_picks.clear();
	ReleaseSRWLockExclusive(&g_picksLock);

	Save();
}

int BgmVolume::EngineValue(int percent)
{
	return Clamp(percent) * (Music::kFullVolume / kFullPercent);
}

void BgmVolume::ApplyToSlot(int slot, int id)
{
	if (!BgmTable::IsValidId(slot))
		return;

	const bool custom = IsCustom(id);

	if (!custom && !g_written[slot])
		return;

	if (!custom)
	{
		BgmTable::SetVolume(slot, g_original[slot]);
		g_written[slot] = false;
		return;
	}

	if (!g_written[slot])
	{
		int current = Music::kFullVolume;

		if (BgmTable::GetVolume(slot, current))
			g_original[slot] = current;

		g_written[slot] = true;
	}

	BgmTable::SetVolume(slot, EngineValue(Get(id)));
}

void BgmVolume::SetCurrent(int slot, int id)
{
	InterlockedExchange(&g_currentSlot, slot);
	InterlockedExchange(&g_currentId, id);
}

void BgmVolume::ApplyNow()
{
	const int slot = BgmTable::CurrentId();

	if (!BgmTable::IsValidId(slot) || oSetBgmVolume == nullptr)
		return;

	ApplyToSlot(slot, IdPlayingIn(slot));

	int wanted = Music::kFullVolume;

	if (!BgmTable::GetVolume(slot, wanted))
		return;

	BgmTable::SetTrackVolume(wanted);
	oSetBgmVolume(BgmTable::BaseVolume(), wanted);
}
