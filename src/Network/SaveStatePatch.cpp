#include "Network/SaveStatePatch.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Hooks/CodePatch.h"
#include "Network/NetcodeMap.h"
#include "Network/SaveStatePool.h"

#include <windows.h>

namespace {

namespace Code = GameOffsets::NetcodeSites;

using MallocFn = void* (__cdecl*)(size_t);
using FreeFn = void(__cdecl*)(void*);

constexpr int kPoolSlots = 24;

class VirtualPages final : public IPageSource
{
public:
	void* Reserve(size_t bytes) override
	{
		return VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	}

	void Release(void* pages) override
	{
		VirtualFree(pages, 0, MEM_RELEASE);
	}
};

VirtualPages g_pages;
SaveStatePool g_pool(g_pages, Code::kSaveStateBytes, kPoolSlots);
SRWLOCK g_lock = SRWLOCK_INIT;

MallocFn g_gameMalloc = nullptr;
FreeFn g_gameFree = nullptr;
bool g_installed = false;

void LogDrained(const SaveStatePool::Counters& counters)
{
	LOG("SaveStatePool: session over, %d save(s) from %d buffer(s), peak %d in use, %d left to the game's malloc",
		counters.served, counters.created, counters.peakBusy, counters.fellBack);
}

void* __cdecl PooledMalloc(size_t bytes)
{
	AcquireSRWLockExclusive(&g_lock);
	void* const buffer = g_pool.Take(bytes);
	ReleaseSRWLockExclusive(&g_lock);

	return buffer != nullptr ? buffer : g_gameMalloc(bytes);
}

void __cdecl PooledFree(void* buffer)
{
	AcquireSRWLockExclusive(&g_lock);
	const SaveStatePool::Returned returned = g_pool.Give(buffer);
	const SaveStatePool::Counters counters = g_pool.GetCounters();

	if (returned == SaveStatePool::Returned::Drained)
		g_pool.ResetCounters();

	ReleaseSRWLockExclusive(&g_lock);

	if (returned == SaveStatePool::Returned::NotOurs)
	{
		g_gameFree(buffer);
		return;
	}

	if (returned == SaveStatePool::Returned::Drained)
		LogDrained(counters);
}

void* g_pooledMallocEntry = reinterpret_cast<void*>(&PooledMalloc);
void* g_pooledFreeEntry = reinterpret_cast<void*>(&PooledFree);

bool IsRuntimeExport(const void* target, const char* name)
{
	HMODULE owner = nullptr;

	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		static_cast<LPCSTR>(target), &owner) || owner == nullptr)
	{
		return false;
	}

	return reinterpret_cast<const void*>(GetProcAddress(owner, name)) == target;
}

void* RuntimeTarget(const uint8_t* call, const char* name)
{
	uint16_t opcode = 0;
	uint32_t slot = 0;
	void* target = nullptr;

	if (call == nullptr || !TryReadMemory(&opcode, call, sizeof(opcode)) || opcode != Code::kIndirectCall ||
		!TryReadMemory(&slot, call + Code::kIndirectCallOperandAt, sizeof(slot)) || !TryRead(slot, target))
	{
		return nullptr;
	}

	return IsRuntimeExport(target, name) ? target : nullptr;
}

bool Redirect(uint8_t* call, void** entry)
{
	const auto operand = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entry));
	return CodePatch::Write(call + Code::kIndirectCallOperandAt, &operand, sizeof(operand));
}

}

bool SaveStatePatch::Install()
{
	if (g_installed || !g_settings.saveStatePool)
		return true;

	const SaveStateSites& sites = NetcodeMap::Addresses().saveState;

	g_gameMalloc = reinterpret_cast<MallocFn>(RuntimeTarget(sites.allocation, "malloc"));
	g_gameFree = reinterpret_cast<FreeFn>(RuntimeTarget(sites.release, "free"));

	if (g_gameMalloc == nullptr || g_gameFree == nullptr)
	{
		LOG("SaveStatePool: the game's state allocation is not the known malloc and free, left alone");
		return false;
	}

	// The release goes first: a pooled buffer must never reach the game's free.
	g_installed = Redirect(sites.release, &g_pooledFreeEntry) && Redirect(sites.allocation, &g_pooledMallocEntry);
	LOG("SaveStatePool: %s", g_installed ? "rollback states reuse their memory" : "could not be put in place");
	return g_installed;
}

bool SaveStatePatch::IsInstalled()
{
	return g_installed;
}
