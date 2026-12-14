#include "Game/ScreenShake.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Training/BattleMap.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

namespace {

namespace CameraOffsets = GameOffsets::Camera;

using CameraQuake_t = int(__fastcall*)(void* self, void* unused, int time, int type, int value);

CameraQuake_t oCameraQuake = nullptr;
uintptr_t g_quakeList = 0;
bool g_hooked = false;
int g_percent = ScreenShake::kFullPercent;
char g_status[192] = "the screen shake data is not where this game version expects it";

int Clamp(int percent)
{
	if (percent < 0)
		return 0;

	if (percent > ScreenShake::kFullPercent)
		return ScreenShake::kFullPercent;

	return percent;
}

int Scaled(int value)
{
	const int wanted = g_percent * (value + ScreenShake::kFullPercent) / ScreenShake::kFullPercent
		- ScreenShake::kFullPercent;

	return wanted < CameraOffsets::kQuakeSilent ? CameraOffsets::kQuakeSilent : wanted;
}

int __fastcall HookedCameraQuake(void* self, void* unused, int time, int type, int value)
{
	if (g_percent >= ScreenShake::kFullPercent)
		return oCameraQuake(self, unused, time, type, value);

	if (g_percent <= 0)
		return oCameraQuake(self, unused, 0, type, value);

	return oCameraQuake(self, unused, time, type, Scaled(value));
}

void ClearPendingShakes()
{
	if (g_quakeList == 0 || !IsInGameModule(g_quakeList))
		return;

	uint8_t empty[CameraOffsets::kQuakeListBytes] = {};
	TryWriteMemory(reinterpret_cast<void*>(g_quakeList), empty, sizeof(empty));
}

uint8_t* ResolveCameraQuake()
{
	const uint8_t* const native = ImageScanner::NativeFunction(CameraOffsets::kQuakeNative);

	if (native == nullptr)
	{
		LOG("ScreenShake: the script native %s was not found", CameraOffsets::kQuakeNative);
		return nullptr;
	}

	std::vector<uint8_t*> candidates;

	for (uint8_t* target : ImageScanner::CallTargets(native))
	{
		if (ImageScanner::ReturnsWith(target, CameraOffsets::kQuakeStackBytes))
			candidates.push_back(target);
	}

	if (candidates.size() == 1)
		return candidates.front();

	LOG("ScreenShake: camera quake has %u candidate(s), expected one", static_cast<unsigned>(candidates.size()));
	return nullptr;
}

uintptr_t ResolveQuakeList(const uint8_t* addQuake)
{
	const uintptr_t camera = BattleMap::Addresses().camera;

	if (camera == 0 || addQuake == nullptr)
		return 0;

	const size_t length = ImageScanner::FunctionLength(addQuake);
	std::set<uintptr_t> offsets;

	for (size_t i = 0; i + CameraOffsets::kLeaDisp32Length <= length; ++i)
	{
		if (addQuake[i] != CameraOffsets::kLea)
			continue;

		if ((addQuake[i + 1] & CameraOffsets::kLeaEcxDisp32Mask) != CameraOffsets::kLeaEcxDisp32)
			continue;

		offsets.insert(ImageScanner::ReadDword(addQuake + i + 2));
	}

	if (offsets.size() == 1)
		return camera + *offsets.begin();

	LOG("ScreenShake: camera quake list offset has %u candidate(s), expected one",
		static_cast<unsigned>(offsets.size()));
	return 0;
}

void Summarise()
{
	if (!g_hooked)
	{
		strncpy_s(g_status, "the screen shake data is not where this game version expects it", _TRUNCATE);
		return;
	}

	if (g_percent >= ScreenShake::kFullPercent)
	{
		strncpy_s(g_status, "MBTL's native screen shake", _TRUNCATE);
		return;
	}

	if (g_percent <= 0)
	{
		strncpy_s(g_status, "screen shake is off", _TRUNCATE);
		return;
	}

	sprintf_s(g_status, "screen shake at %d%% of MBTL's", g_percent);
}

}

void ScreenShake::Install()
{
	g_percent = Clamp(g_settings.screenShake);
	g_settings.screenShake = g_percent;

	uint8_t* const target = ResolveCameraQuake();
	g_quakeList = ResolveQuakeList(target);

	Anchors::Record("Camera quake", reinterpret_cast<uintptr_t>(target), "screen shake strength");
	Anchors::Record("Camera quake list", g_quakeList, "clear active screen shake");

	if (target == nullptr)
	{
		Summarise();
		LOG("ScreenShake: %s", g_status);
		return;
	}

	g_hooked = HookManager::CreateHook(target, reinterpret_cast<void*>(&HookedCameraQuake),
		reinterpret_cast<void**>(&oCameraQuake), "camera quake");

	Summarise();
	LOG("ScreenShake: %s", g_status);
}

bool ScreenShake::IsAvailable()
{
	return g_hooked;
}

int ScreenShake::GetIntensity()
{
	return g_percent;
}

void ScreenShake::SetIntensity(int percent)
{
	const int wanted = Clamp(percent);

	if (wanted == g_percent)
		return;

	g_percent = wanted;

	if (wanted <= 0)
		ClearPendingShakes();

	Summarise();
}

const char* ScreenShake::StatusText()
{
	return g_status;
}
