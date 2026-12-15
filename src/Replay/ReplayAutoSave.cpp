#include "Replay/ReplayAutoSave.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Replay/ReplayListMap.h"
#include "Replay/ReplayPlayback.h"

#include <cstdint>
#include <cstring>

namespace {

namespace List = GameOffsets::ReplayList;

using ResultStep_t = int(__cdecl*)();

ResultStep_t oResultStep = nullptr;
bool g_available = false;
bool g_logged = false;

class AutoSaveOn
{
public:
	AutoSaveOn() : m_options(reinterpret_cast<uint8_t*>(ReplayListMap::Addresses().autoSave))
	{
		std::memcpy(m_chosen, m_options, sizeof(m_chosen));
		std::memset(m_options, 1, sizeof(m_chosen));
	}

	~AutoSaveOn()
	{
		std::memcpy(m_options, m_chosen, sizeof(m_chosen));
	}

	AutoSaveOn(const AutoSaveOn&) = delete;
	AutoSaveOn& operator=(const AutoSaveOn&) = delete;

private:
	uint8_t* m_options;
	uint8_t m_chosen[List::kAutoSaveKinds] = {};
};

int __cdecl HookedResultStep()
{
	if (!g_settings.replayAutoExport || ReplayPlayback::IsPlaying())
		return oResultStep();

	if (!g_logged)
	{
		g_logged = true;
		LOG("ReplayAutoSave: the result screen runs with the game's auto save on");
	}

	const AutoSaveOn on;
	return oResultStep();
}

}

bool ReplayAutoSave::Install()
{
	if (!ReplayListMap::CanAutoSave())
		return false;

	g_available = HookManager::CreateAndEnableHook(ReplayListMap::Addresses().resultStep,
		reinterpret_cast<void*>(&HookedResultStep), reinterpret_cast<void**>(&oResultStep), "result screen step");
	return g_available;
}

bool ReplayAutoSave::IsAvailable()
{
	return g_available;
}
