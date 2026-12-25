#include "Hooks/HookManager.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/Direct3D11/OwnMethods.h"

#include <MinHook.h>

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr int kMaxJmpHops = 8;
constexpr size_t kReportedBytes = 8;
constexpr DWORD kWatchdogIntervalMs = 3000;
constexpr DWORD kHookSettleMs = 2000;

struct Record
{
	void* requested;
	void* resolved;
	void* detour;
	std::string label;
	DWORD createdTick;
	bool enabled;
	bool reported;
};

std::vector<Record> g_hooks;
SRWLOCK g_lock = SRWLOCK_INIT;
bool g_initialized = false;
HANDLE g_watchdogThread = nullptr;
HANDLE g_watchdogStop = nullptr;

bool IsExecutableAddress(const void* address)
{
	if (address == nullptr)
		return false;

	MEMORY_BASIC_INFORMATION mbi = {};
	if (VirtualQuery(address, &mbi, sizeof(mbi)) == 0 || mbi.State != MEM_COMMIT)
		return false;

	const DWORD executable = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
	if ((mbi.Protect & executable) == 0)
		return false;

	return (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
}

bool ReadJumpTarget(const uint8_t* code, void* address, void*& outTarget)
{
	if (code[0] == 0xE9)
	{
		int32_t rel = 0;
		std::memcpy(&rel, code + 1, sizeof(rel));
		outTarget = static_cast<uint8_t*>(address) + 5 + rel;
		return true;
	}

	if (code[0] == 0xEB)
	{
		const int8_t rel = static_cast<int8_t>(code[1]);
		outTarget = static_cast<uint8_t*>(address) + 2 + rel;
		return true;
	}

	if (code[0] == 0xFF && code[1] == 0x25)
	{
		uintptr_t slotAddr = 0;
		std::memcpy(&slotAddr, code + 2, sizeof(slotAddr));
		void* target = nullptr;
		if (!TryReadMemory(&target, reinterpret_cast<const void*>(slotAddr), sizeof(target)))
			return false;

		outTarget = target;
		return true;
	}

	return false;
}

HMODULE ModuleOf(const void* address)
{
	HMODULE owner = nullptr;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<LPCSTR>(address), &owner))
	{
		return nullptr;
	}

	return owner;
}

bool LeavesModule(const void* from, const void* to)
{
	const HMODULE fromModule = ModuleOf(from);
	if (fromModule == nullptr)
		return true;

	return ModuleOf(to) != fromModule;
}

bool NextJumpTarget(void* current, bool foreignOnly, void*& outNext)
{
	uint8_t bytes[8] = {};
	if (!IsExecutableAddress(current) || !TryReadMemory(bytes, current, sizeof(bytes)))
		return false;

	void* next = nullptr;
	if (!ReadJumpTarget(bytes, current, next))
		return false;

	if (next == nullptr || next == current || !IsExecutableAddress(next))
		return false;

	if (foreignOnly && !LeavesModule(current, next))
		return false;

	outNext = next;
	return true;
}

void* WalkJmpChain(void* target, bool foreignOnly, int* outHops)
{
	if (outHops != nullptr)
		*outHops = 0;

	if (target == nullptr)
		return nullptr;

	void* current = target;

	for (int hop = 0; hop < kMaxJmpHops; ++hop)
	{
		void* next = nullptr;
		if (!NextJumpTarget(current, foreignOnly, next))
			break;

		current = next;
		if (outHops != nullptr)
			*outHops = hop + 1;
	}

	return current;
}

void* ResolvedFor(void* target)
{
	AcquireSRWLockShared(&g_lock);
	for (const Record& record : g_hooks)
	{
		if (record.requested == target || record.resolved == target)
		{
			void* const found = record.resolved;
			ReleaseSRWLockShared(&g_lock);
			return found;
		}
	}
	ReleaseSRWLockShared(&g_lock);

	return HookManager::SkipJmpChain(target);
}

bool AlreadyHookedLocked(const void* resolved, std::string& outExisting)
{
	for (const Record& record : g_hooks)
	{
		if (record.resolved == resolved)
		{
			outExisting = record.label;
			return true;
		}
	}

	return false;
}

void Remember(void* requested, void* resolved, void* detour, const char* label)
{
	AcquireSRWLockExclusive(&g_lock);
	g_hooks.push_back({ requested, resolved, detour, label, GetTickCount(), false, false });
	ReleaseSRWLockExclusive(&g_lock);
}

void MarkEnabled(void* target, bool enabled)
{
	AcquireSRWLockExclusive(&g_lock);

	for (Record& record : g_hooks)
	{
		if (target == MH_ALL_HOOKS || record.requested == target || record.resolved == target)
			record.enabled = enabled;
	}

	ReleaseSRWLockExclusive(&g_lock);
}

bool Ready(void* detour, void** original, const char* label)
{
	if (g_initialized && detour != nullptr && original != nullptr)
		return true;

	LOG("Hook '%s' refused: the hook manager is not ready or an address is missing", label);
	return false;
}

std::string FirstBytesOf(const void* target)
{
	uint8_t bytes[kReportedBytes] = {};
	if (!TryReadMemory(bytes, target, sizeof(bytes)))
		return "unreadable";

	std::string text;
	for (const uint8_t byte : bytes)
	{
		char digits[4] = {};
		sprintf_s(digits, "%02X ", byte);
		text += digits;
	}

	text.pop_back();
	return text;
}

const char* RtssAdvice()
{
	if (GetModuleHandleA("RTSSHooks.dll") == nullptr && GetModuleHandleA("RTSSHooks64.dll") == nullptr)
		return "";

	return " RTSS is running: enable 'Use Microsoft Detours API hooking' in RTSS Settings / General / Injection "
		"properties, or set this game's RTSS Application detection level to None.";
}

void VerifyHooksOnce()
{
	const DWORD now = GetTickCount();

	AcquireSRWLockExclusive(&g_lock);

	for (Record& record : g_hooks)
	{
		if (!record.enabled || now - record.createdTick < kHookSettleMs)
			continue;

		int hops = 0;
		void* const endpoint = WalkJmpChain(record.resolved, false, &hops);

		if (endpoint == record.detour)
		{
			record.reported = false;
			continue;
		}

		if (record.reported)
			continue;

		record.reported = true;

		if (hops == 0)
		{
			LOG("Hook integrity: '%s' at %s has no jump to %s, its first bytes are %s.%s",
				record.label.c_str(), DescribeAddress(reinterpret_cast<uintptr_t>(record.resolved)).c_str(),
				DescribeAddress(reinterpret_cast<uintptr_t>(record.detour)).c_str(),
				FirstBytesOf(record.resolved).c_str(), RtssAdvice());
		}
		else
		{
			LOG("Hook integrity: another hook engine now sits in front of '%s' at %s (%d jump(s) to %s).",
				record.label.c_str(), DescribeAddress(reinterpret_cast<uintptr_t>(record.resolved)).c_str(),
				hops, DescribeAddress(reinterpret_cast<uintptr_t>(endpoint)).c_str());
		}
	}

	ReleaseSRWLockExclusive(&g_lock);
}

DWORD WINAPI IntegrityWatchdog(LPVOID)
{
	while (WaitForSingleObject(g_watchdogStop, kWatchdogIntervalMs) == WAIT_TIMEOUT)
		VerifyHooksOnce();

	return 0;
}

}

bool HookManager::Initialize()
{
	if (g_initialized)
		return true;

	const MH_STATUS status = MH_Initialize();
	if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED)
	{
		LOG("MH_Initialize failed: %s", MH_StatusToString(status));
		return false;
	}

	g_initialized = true;
	return true;
}

void HookManager::Shutdown()
{
	StopIntegrityWatchdog();

	if (!g_initialized)
		return;

	MH_DisableHook(MH_ALL_HOOKS);
	MH_Uninitialize();

	AcquireSRWLockExclusive(&g_lock);
	g_hooks.clear();
	ReleaseSRWLockExclusive(&g_lock);

	g_initialized = false;
}

void* HookManager::SkipJmpChain(void* target, int* outHops)
{
	return WalkJmpChain(target, true, outHops);
}

bool HookManager::CreateHook(void* target, void* detour, void** original, const char* label)
{
	if (!Ready(detour, original, label) || target == nullptr)
		return false;

	int hops = 0;
	void* const resolved = SkipJmpChain(target, &hops);

	if (ModuleOf(resolved) == GetModModuleHandle() && !Device11::OwnMethods::Contains(resolved))
	{
		LOG("Hook '%s' refused: %s already resolves inside this mod", label,
			DescribeAddress(reinterpret_cast<uintptr_t>(target)).c_str());
		return false;
	}

	std::string existing;
	AcquireSRWLockShared(&g_lock);
	const bool duplicate = AlreadyHookedLocked(resolved, existing);
	ReleaseSRWLockShared(&g_lock);

	if (duplicate)
	{
		LOG("Hook '%s' refused: %s is already hooked as '%s'", label,
			DescribeAddress(reinterpret_cast<uintptr_t>(resolved)).c_str(), existing.c_str());
		return false;
	}

	const MH_STATUS status = MH_CreateHook(resolved, detour, original);
	if (status != MH_OK)
	{
		LOG("MH_CreateHook '%s' failed: %s", label, MH_StatusToString(status));
		return false;
	}

	Remember(target, resolved, detour, label);

	if (hops > 0)
	{
		LOG("Hook '%s' created at %s (%d jump(s) past %s, installed behind another hook)", label,
			DescribeAddress(reinterpret_cast<uintptr_t>(resolved)).c_str(), hops,
			DescribeAddress(reinterpret_cast<uintptr_t>(target)).c_str());
	}
	else
	{
		LOG("Hook '%s' created at %s", label, DescribeAddress(reinterpret_cast<uintptr_t>(resolved)).c_str());
	}

	return true;
}

bool HookManager::CreateApiHook(const wchar_t* module, const char* function, void* detour, void** original)
{
	if (!Ready(detour, original, function) || module == nullptr || function == nullptr)
		return false;

	const HMODULE handle = GetModuleHandleW(module);
	if (handle == nullptr)
	{
		LOG("CreateApiHook '%s' failed: module is not loaded", function);
		return false;
	}

	void* const target = reinterpret_cast<void*>(GetProcAddress(handle, function));
	if (target == nullptr)
	{
		LOG("CreateApiHook '%s' failed: export not found", function);
		return false;
	}

	return CreateHook(target, detour, original, function);
}

bool HookManager::CreateAndEnableHook(void* target, void* detour, void** original, const char* label)
{
	if (!CreateHook(target, detour, original, label))
		return false;

	void* const resolved = ResolvedFor(target);
	const MH_STATUS status = MH_EnableHook(resolved);
	if (status != MH_OK)
	{
		LOG("MH_EnableHook '%s' failed: %s", label, MH_StatusToString(status));
		return false;
	}

	MarkEnabled(target, true);
	return true;
}

bool HookManager::SetHookEnabled(void* target, bool enabled)
{
	if (!g_initialized || target == nullptr)
		return false;

	void* const resolved = ResolvedFor(target);
	const MH_STATUS status = enabled ? MH_EnableHook(resolved) : MH_DisableHook(resolved);
	if (status != MH_OK && status != MH_ERROR_ENABLED && status != MH_ERROR_DISABLED)
	{
		LOG("HookManager::SetHookEnabled(%p, %d) failed: %s", target, enabled ? 1 : 0, MH_StatusToString(status));
		return false;
	}

	MarkEnabled(target, enabled);
	return true;
}

// Each single change pauses every thread for about 55 ms: eleven of them froze the start of training for 620 ms.
bool HookManager::SetHooksEnabled(const std::vector<void*>& targets, bool enabled)
{
	if (!g_initialized)
		return false;

	for (void* target : targets)
	{
		if (target == nullptr)
			continue;

		void* const resolved = ResolvedFor(target);
		const MH_STATUS status = enabled ? MH_QueueEnableHook(resolved) : MH_QueueDisableHook(resolved);
		if (status != MH_OK)
			LOG("HookManager::SetHooksEnabled(%p, %d) failed: %s", target, enabled ? 1 : 0, MH_StatusToString(status));
	}

	const MH_STATUS status = MH_ApplyQueued();
	if (status != MH_OK)
	{
		LOG("HookManager::SetHooksEnabled(%d) failed: %s", enabled ? 1 : 0, MH_StatusToString(status));
		return false;
	}

	for (void* target : targets)
	{
		if (target != nullptr)
			MarkEnabled(target, enabled);
	}

	return true;
}

bool HookManager::EnableAllHooks()
{
	if (!g_initialized)
		return false;

	const MH_STATUS status = MH_EnableHook(MH_ALL_HOOKS);
	if (status != MH_OK)
	{
		LOG("MH_EnableHook failed: %s", MH_StatusToString(status));
		return false;
	}

	MarkEnabled(MH_ALL_HOOKS, true);
	LOG("Hooks enabled");
	return true;
}

void HookManager::StartIntegrityWatchdog()
{
	if (g_watchdogThread != nullptr)
		return;

	g_watchdogStop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	if (g_watchdogStop == nullptr)
		return;

	g_watchdogThread = CreateThread(nullptr, 0, &IntegrityWatchdog, nullptr, 0, nullptr);
	if (g_watchdogThread == nullptr)
	{
		CloseHandle(g_watchdogStop);
		g_watchdogStop = nullptr;
	}
}

void HookManager::StopIntegrityWatchdog()
{
	if (g_watchdogStop != nullptr)
		SetEvent(g_watchdogStop);

	if (g_watchdogThread != nullptr)
	{
		WaitForSingleObject(g_watchdogThread, 2000);
		CloseHandle(g_watchdogThread);
		g_watchdogThread = nullptr;
	}

	if (g_watchdogStop != nullptr)
	{
		CloseHandle(g_watchdogStop);
		g_watchdogStop = nullptr;
	}
}

void HookManager::Snapshot(std::vector<Hook>& out)
{
	out.clear();

	AcquireSRWLockShared(&g_lock);

	for (const Record& record : g_hooks)
		out.push_back({ record.label, DescribeAddress(reinterpret_cast<uintptr_t>(record.resolved)), record.enabled });

	ReleaseSRWLockShared(&g_lock);
}
