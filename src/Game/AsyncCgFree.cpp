#include "Game/AsyncCgFree.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"

#include <Windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

namespace Cg = GameOffsets::CgFree;

constexpr int kQueueCapacity = 32768;
constexpr int kQueueMask = kQueueCapacity - 1;
constexpr int kWorkerBatch = 256;

using FreeFn = void(__cdecl*)(void*);
using CgFreeFn = void(__fastcall*)(void*, void*);

CgFreeFn g_freeBuffersOriginal = nullptr;
CgFreeFn g_freeResourcesOriginal = nullptr;

FreeFn g_gameFree = nullptr;
SRWLOCK g_queueLock = SRWLOCK_INIT;
void* g_queue[kQueueCapacity] = {};
int g_head = 0;
int g_tail = 0;
int g_queued = 0;

HANDLE g_wake = nullptr;
HANDLE g_worker = nullptr;
volatile LONG g_stopping = 0;
volatile LONG g_offloadedCount = 0;
volatile LONG g_syncFallbackCount = 0;
bool g_installed = false;
char g_status[160] = "not installed";

bool MatchesImportLoad(uintptr_t siteRva, uint8_t op0, uint8_t op1, uintptr_t importRva)
{
	const uintptr_t base = GetGameBaseAddress();
	if (base == 0)
		return false;

	uint8_t bytes[6] = {};
	const uintptr_t addr = base + siteRva;
	if (!IsInGameModule(addr) || !TryReadMemory(bytes, reinterpret_cast<const void*>(addr), sizeof(bytes)))
		return false;

	if (bytes[0] != op0 || bytes[1] != op1)
		return false;

	uint32_t target = 0;
	std::memcpy(&target, bytes + 2, sizeof(target));
	return target == static_cast<uint32_t>(base + importRva);
}

void EnqueueBatch(void* const* pointers, int count)
{
	if (count <= 0)
		return;

	int pushed = 0;

	AcquireSRWLockExclusive(&g_queueLock);
	while (pushed < count && g_queued < kQueueCapacity)
	{
		g_queue[g_tail] = pointers[pushed++];
		g_tail = (g_tail + 1) & kQueueMask;
		++g_queued;
	}
	ReleaseSRWLockExclusive(&g_queueLock);

	if (pushed > 0)
	{
		InterlockedAdd(&g_offloadedCount, pushed);
		SetEvent(g_wake);
	}

	for (int i = pushed; i < count; ++i)
	{
		g_gameFree(pointers[i]);
		InterlockedIncrement(&g_syncFallbackCount);
	}
}

int PopBatch(void** out, int capacity)
{
	int count = 0;

	AcquireSRWLockExclusive(&g_queueLock);
	while (count < capacity && g_queued > 0)
	{
		out[count++] = g_queue[g_head];
		g_head = (g_head + 1) & kQueueMask;
		--g_queued;
	}
	ReleaseSRWLockExclusive(&g_queueLock);

	return count;
}

DWORD WINAPI Worker(LPVOID)
{
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

	void* batch[kWorkerBatch] = {};

	while (WaitForSingleObject(g_wake, INFINITE) == WAIT_OBJECT_0)
	{
		for (;;)
		{
			const int count = PopBatch(batch, kWorkerBatch);
			if (count == 0)
				break;

			for (int i = 0; i < count; ++i)
				g_gameFree(batch[i]);
		}

		if (InterlockedCompareExchange(&g_stopping, 0, 0) != 0)
			break;
	}

	return 0;
}

void __fastcall HookedCgFreeBuffers(void* self, void* unused)
{
	if (!g_settings.asyncCgFree || self == nullptr || g_gameFree == nullptr)
	{
		g_freeBuffersOriginal(self, unused);
		return;
	}

	uint8_t* const base = reinterpret_cast<uint8_t*>(self);
	void** const pointers = reinterpret_cast<void**>(base + Cg::kBufferArrayOffset);
	void* collected[Cg::kSlotCount] = {};
	int count = 0;

	for (int i = 0; i < Cg::kSlotCount; ++i)
	{
		if (pointers[i] != nullptr)
			collected[count++] = pointers[i];
	}

	std::memset(pointers, 0, sizeof(void*) * Cg::kSlotCount);
	std::memset(base + Cg::kSizeArrayOffset, 0, sizeof(uint32_t) * Cg::kSlotCount);
	base[Cg::kLoadedFlagOffset] = 0;

	EnqueueBatch(collected, count);
}

void __fastcall HookedCgFreeResources(void* self, void* unused)
{
	if (g_settings.asyncCgFree && self != nullptr && g_gameFree != nullptr)
	{
		uint8_t* const entryBase = reinterpret_cast<uint8_t*>(self) + Cg::kResourceArrayOffset;
		void* collected[kWorkerBatch] = {};
		int count = 0;

		for (int i = 0; i < Cg::kSlotCount; ++i)
		{
			uint8_t* const entry = entryBase + static_cast<size_t>(i) * Cg::kResourceStride;
			void** const ptrA = reinterpret_cast<void**>(entry + Cg::kResourcePtrAOffset);
			void** const ptrB = reinterpret_cast<void**>(entry + Cg::kResourcePtrBOffset);

			if (*ptrA != nullptr)
			{
				collected[count++] = *ptrA;
				*ptrA = nullptr;
				if (count == kWorkerBatch)
				{
					EnqueueBatch(collected, count);
					count = 0;
				}
			}

			if (*ptrB != nullptr)
			{
				collected[count++] = *ptrB;
				*ptrB = nullptr;
				if (count == kWorkerBatch)
				{
					EnqueueBatch(collected, count);
					count = 0;
				}
			}
		}

		EnqueueBatch(collected, count);
	}

	g_freeResourcesOriginal(self, unused);
}

bool Refuse(const char* why)
{
	strncpy_s(g_status, why, _TRUNCATE);
	LOG("AsyncCgFree: %s", g_status);
	return false;
}

}

bool AsyncCgFree::Install()
{
	if (g_installed)
		return true;

	if (Compat::SafeMode())
		return Refuse("off in safe mode");

	if (!MatchesImportLoad(Cg::kSiteCgFreeBuffersImport, 0x8B, 0x1D, Cg::kFreeImport) ||
		!MatchesImportLoad(Cg::kSiteCgFreeResourcesImport, 0x8B, 0x0D, Cg::kFreeImport))
	{
		return Refuse("game code does not match measured build");
	}

	const uintptr_t base = GetGameBaseAddress();
	void* freeAddress = nullptr;
	if (!TryReadMemory(&freeAddress, reinterpret_cast<const void*>(base + Cg::kFreeImport), sizeof(freeAddress)) ||
		freeAddress == nullptr)
	{
		return Refuse("could not resolve game CRT free");
	}

	g_gameFree = reinterpret_cast<FreeFn>(freeAddress);
	g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	if (g_wake == nullptr)
		return Refuse("could not create worker wake event");

	g_worker = CreateThread(nullptr, 0, &Worker, nullptr, 0, nullptr);
	if (g_worker == nullptr)
	{
		CloseHandle(g_wake);
		g_wake = nullptr;
		return Refuse("could not start worker thread");
	}

	if (!HookManager::CreateHook(reinterpret_cast<void*>(base + Cg::kFnCgFreeBuffers),
			reinterpret_cast<void*>(&HookedCgFreeBuffers), reinterpret_cast<void**>(&g_freeBuffersOriginal),
			"CgFreeBuffers") ||
		!HookManager::CreateHook(reinterpret_cast<void*>(base + Cg::kFnCgFreeResources),
			reinterpret_cast<void*>(&HookedCgFreeResources), reinterpret_cast<void**>(&g_freeResourcesOriginal),
			"CgFreeResources"))
	{
		Shutdown();
		return Refuse("could not hook CG teardown routines");
	}

	g_installed = true;
	strncpy_s(g_status, "on", _TRUNCATE);
	LOG("AsyncCgFree: offloaded CG buffer frees to background worker");
	return true;
}

void AsyncCgFree::Shutdown()
{
	InterlockedExchange(&g_stopping, 1);

	if (g_wake != nullptr)
		SetEvent(g_wake);

	if (g_worker != nullptr)
	{
		WaitForSingleObject(g_worker, 1000);
		CloseHandle(g_worker);
		g_worker = nullptr;
	}

	if (g_wake != nullptr)
	{
		CloseHandle(g_wake);
		g_wake = nullptr;
	}
}

const char* AsyncCgFree::StatusText()
{
	if (!g_installed)
		return g_status;

	sprintf_s(g_status, "on: %ld buffers freed in background", static_cast<long>(g_offloadedCount));
	return g_status;
}
