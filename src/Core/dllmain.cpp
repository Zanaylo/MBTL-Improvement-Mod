#include "Addons/AddonModule.h"
#include "Core/Compat.h"
#include "Core/ConfigBoot.h"
#include "Core/FullscreenOptimizations.h"
#include "Core/Harness/Harness.h"
#include "Core/IniStore.h"
#include "Core/ProcessTuning.h"
#include "Core/Profiler.h"
#include "Core/Settings.h"
#include "Core/WindowsPointer.h"
#include "Core/crashdump.h"
#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/D3D9Hooks.h"
#include "D3D9/D3D9Proxy.h"
#include "D3D9/DeviceHooks.h"
#include "Game/AsyncCgFree.h"
#include "Game/CharacterIndexGuard.h"
#include "Game/Display/DisplaySync.h"
#include "Game/GameAsserts.h"
#include "Game/GameKeyboard.h"
#include "Game/GameRestart.h"
#include "Game/Menus/ExtendedColours.h"
#include "Game/ColourSlots.h"
#include "Game/HiddenCharacters.h"
#include "Game/MemoryMap.h"
#include "Game/ModFiles.h"
#include "Game/MirrorColourRule.h"
#include "Game/SaveDataGuard.h"
#include "Game/ScreenShake.h"
#include "Game/TitleMouseGuard.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Music/MusicModule.h"
#include "Network/NetworkModule.h"
#include "Overlay/FrameMeterHud.h"
#include "Overlay/Hud/HealthReadout.h"
#include "Overlay/Hud/ProrationHud.h"
#include "Overlay/Hud/ReplayTimelineHud.h"
#include "Overlay/Hud/TakeoverHud.h"
#include "Overlay/WindowManager.h"
#include "Palette/PaletteModule.h"
#include "Performance/PerformanceModule.h"
#include "Performance/PumpWait.h"
#include "Replay/ReplayModule.h"
#include "Stages/StageTable.h"
#include "Stages/StagesModule.h"
#include "Training/TrainingModule.h"
#include "Web/UpdateCheck.h"
#include "Web/UpdateInstall.h"

#include <windows.h>

#include <string>
#include <ctime>
#include <cstdint>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {

constexpr DWORD kSlowStageMs = 50;

using DirectInput8Create_t = HRESULT(WINAPI*)(HINSTANCE, DWORD, const GUID&, void**, void*);
using StageFn = void (*)();

HANDLE g_instanceMutex = nullptr;
bool g_secondInstance = false;
bool g_mapped = false;

HMODULE g_originalDinput = nullptr;
DirectInput8Create_t g_originalDirectInput8Create = nullptr;
SRWLOCK g_dinputLock = SRWLOCK_INIT;
bool g_dinputLoadAttempted = false;

int LogStageFault(const char* name, DWORD code)
{
	LOG("Stage '%s' faulted (0x%08lX). Continuing without it.", name, static_cast<unsigned long>(code));
	return EXCEPTION_EXECUTE_HANDLER;
}

void RunStage(const char* name, StageFn stage)
{
	const DWORD started = GetTickCount();

	__try
	{
		stage();
	}
	__except (LogStageFault(name, GetExceptionCode()))
	{
	}

	const DWORD elapsed = GetTickCount() - started;

	if (elapsed >= kSlowStageMs)
		LOG("Stage '%s' took %lu ms", name, static_cast<unsigned long>(elapsed));
}

void LoadOriginalDinput()
{
	std::string path = g_settings.dinputWrapper;
	if (path.empty())
		path = GetSystemDirectoryPath() + "dinput8.dll";

	g_originalDinput = LoadLibraryA(path.c_str());
	if (!g_originalDinput)
	{
		LOG("Could not load the original dinput8 from %s (error %lu)", path.c_str(), GetLastError());
		return;
	}

	if (g_originalDinput == GetModModuleHandle())
	{
		LOG("%s resolved back to this mod, so there is nothing to chain to", path.c_str());
		g_originalDinput = nullptr;
		return;
	}

	g_originalDirectInput8Create = reinterpret_cast<DirectInput8Create_t>(
		GetProcAddress(g_originalDinput, "DirectInput8Create"));

	if (!g_originalDirectInput8Create)
	{
		LOG("DirectInput8Create not found in %s", path.c_str());
		return;
	}

	LOG("Original dinput8 loaded from %s", path.c_str());
}

bool EnsureOriginalDinputLoaded()
{
	AcquireSRWLockExclusive(&g_dinputLock);

	if (!g_dinputLoadAttempted)
	{
		g_dinputLoadAttempted = true;
		LoadOriginalDinput();
	}

	const bool ready = g_originalDirectInput8Create != nullptr;
	ReleaseSRWLockExclusive(&g_dinputLock);
	return ready;
}

void Stage_Settings()
{
	Settings::Load();
}

void Stage_MemoryMap()
{
	g_mapped = MemoryMap::Initialize();
}

void Stage_StageTable()
{
	StageTable::Initialize();
}

void Stage_FileOverrides()
{
	if (!g_settings.modFilesEnabled)
	{
		LOG("Mods are turned off in the ini ([ModFiles] Enabled = 0)");
		return;
	}

	if (!g_mapped)
		return;

	ModFiles::Initialize();
}

void Stage_UpdateCheck()
{
	DeviceHooks::AddListener(UpdateInstall::Listener());
	UpdateCheck::Start();
}

void Stage_Overlay()
{
	ProcessTuning::Initialize();
	Profiler::SetEnabled(g_settings.profiler);
	WindowsPointer::Install();

	DeviceHooks::AddListener(AddonModule::Listener());
	DeviceHooks::AddListener(FrameMeterHud::Listener());
	DeviceHooks::AddListener(HealthReadout::Listener());
	DeviceHooks::AddListener(ProrationHud::Listener());
	DeviceHooks::AddListener(TakeoverHud::Listener());
	DeviceHooks::AddListener(ReplayTimelineHud::Listener());
	DeviceHooks::AddListener(&WindowManager::GetInstance());
	D3D9Hooks::Install();
}

std::string LinkedAt()
{
	const auto* const base = reinterpret_cast<const uint8_t*>(&__ImageBase);
	const auto* const headers = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + __ImageBase.e_lfanew);
	const __time64_t linked = headers->FileHeader.TimeDateStamp;

	tm utc = {};
	_gmtime64_s(&utc, &linked);

	char text[32] = {};
	strftime(text, sizeof(text), "%Y-%m-%d %H:%M UTC", &utc);
	return text;
}

void Install()
{
	CreateModDirectories();
	RunStage("settings", Stage_Settings);
	OpenLogger();
	InstallCrashHandler();

	LOG("%s %s (built %s) starting, loaded as %s", MBTL_IM_NAME, MBTL_IM_VERSION, LinkedAt().c_str(), D3D9Proxy::LoadedAs());
	ConfigBoot::LogSummary();
	Compat::Detect();
	RunStage("fullscreen optimizations", FullscreenOptimizations::Restore);
	RunStage("quiet window", Harness::InstallEarly);

	if (!HookManager::Initialize())
	{
		LOG("HookManager could not start, so nothing is modded this run");
		return;
	}

	const bool streamer = Settings::IsStreamerModeFrozen();
	if (streamer)
		LOG("Streamer mode is active; suppressing custom files, stages, music, palettes, and roster edits");

	RunStage("memory map", Stage_MemoryMap);
	RunStage("stage table", Stage_StageTable);
	if (!streamer)
	{
		RunStage("file overrides", Stage_FileOverrides);
		RunStage("stages", StagesModule::Install);
		RunStage("music", MusicModule::Install);
	}
	RunStage("training", TrainingModule::Install);
	RunStage("replay", ReplayModule::Install);
	RunStage("network", NetworkModule::Install);
	RunStage("performance", PerformanceModule::Install);
	if (!streamer)
	{
		RunStage("palettes", PaletteModule::Install);
		RunStage("hidden characters", HiddenCharacters::Install);
		RunStage("colour slots", ColourSlots::Install);
		RunStage("extended colours", ExtendedColours::Install);
	}
	RunStage("save data guard", SaveDataGuard::Install);
	RunStage("character index guard", CharacterIndexGuard::Install);
	RunStage("game asserts", GameAsserts::Install);
	RunStage("title mouse guard", TitleMouseGuard::Install);
	RunStage("mirror colour rule", MirrorColourRule::Install);
	RunStage("game restart", GameRestart::Install);
	RunStage("screen shake", ScreenShake::Install);
	RunStage("game keyboard", GameKeyboard::Install);
	RunStage("update check", Stage_UpdateCheck);
	RunStage("overlay", Stage_Overlay);
	RunStage("test harness", Harness::Start);

	HookManager::EnableAllHooks();
	HookManager::StartIntegrityWatchdog();
	ImageScanner::ReleaseCallIndex();

	LOG("Initialization finished");
}

}

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version, const GUID& riid, void** out,
	void* outer)
{
	if (!EnsureOriginalDinputLoaded())
		return E_FAIL;

	return g_originalDirectInput8Create(instance, version, riid, out, outer);
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reasonForCall, LPVOID reserved)
{
	if (reasonForCall == DLL_PROCESS_ATTACH)
	{
		SetModModuleHandle(module);
		DisableThreadLibraryCalls(module);

		char mutexName[64] = {};
		sprintf_s(mutexName, "MBTL_IM_instance_%lu", GetCurrentProcessId());

		g_instanceMutex = CreateMutexA(nullptr, TRUE, mutexName);
		g_secondInstance = g_instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS;

		if (!g_secondInstance)
			Install();

		return TRUE;
	}

	if (reasonForCall != DLL_PROCESS_DETACH)
		return TRUE;

	if (reserved)
	{
		Ini::FlushOnExit();
		CloseLogger();
		return TRUE;
	}

	if (g_instanceMutex)
	{
		ReleaseMutex(g_instanceMutex);
		CloseHandle(g_instanceMutex);
		g_instanceMutex = nullptr;
	}

	if (g_secondInstance)
		return TRUE;

	AddonModule::Shutdown();
	NetworkModule::Shutdown();
	DisplaySync::Shutdown();
	PumpWait::Shutdown();
	AsyncCgFree::Shutdown();
	ProcessTuning::Shutdown();
	HookManager::Shutdown();
	Ini::FlushOnExit();

	if (g_originalDinput)
	{
		FreeLibrary(g_originalDinput);
		g_originalDinput = nullptr;
	}

	CloseLogger();
	return TRUE;
}
