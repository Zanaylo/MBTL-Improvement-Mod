#include "Music/TrackLoader.h"

#include "Core/Compat.h"
#include "Core/logger.h"
#include "Game/GameOffsets.h"
#include "Hooks/CodePatch.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Music/TrackLoads.h"

#include <windows.h>

#include <cstring>
#include <new>
#include <vector>

namespace {

namespace Music = GameOffsets::Music;

constexpr size_t kLockCallBytes = 11;
constexpr size_t kEnterCalls = 1;
constexpr size_t kLeaveCalls = 2;
constexpr int kNoFlags = 0;

using DestroyTrack_t = void*(__fastcall*)(void* track, void* unused, int flags);

void* g_load = nullptr;
DestroyTrack_t g_destroy = nullptr;

SRWLOCK g_lock = SRWLOCK_INIT;
TrackLoads g_loads;
HANDLE g_wake = nullptr;
thread_local bool t_deferNext = false;

void Destroy(void* track)
{
	if (track != nullptr)
		g_destroy(track, nullptr, kNoFlags);
}

void* CallLoad(const char* path, int loops, double loopStart)
{
	void* track = nullptr;

	__asm
	{
		movsd xmm3, loopStart
		push loops
		push path
		call g_load
		mov track, eax
	}

	return track;
}

// The game keeps 39 MB per track, and the 32-bit process can run out of a block that size.
void* LoadOrNothing(const TrackRequest& request)
{
	try
	{
		return CallLoad(request.path, request.loops, request.loopStart);
	}
	catch (const std::bad_alloc&)
	{
		LOG("TrackLoader: no memory left for %s", request.path);
		return nullptr;
	}
}

bool TakeRequest(TrackRequest& request, unsigned& ticket)
{
	AcquireSRWLockExclusive(&g_lock);
	const bool taken = g_loads.Take(request, ticket);
	ReleaseSRWLockExclusive(&g_lock);
	return taken;
}

bool CompleteRequest(unsigned ticket, void* track)
{
	AcquireSRWLockExclusive(&g_lock);
	const bool wanted = g_loads.Complete(ticket, track);
	ReleaseSRWLockExclusive(&g_lock);
	return wanted;
}

DWORD WINAPI Worker(LPVOID)
{
	TrackRequest request = {};
	unsigned ticket = 0;

	while (WaitForSingleObject(g_wake, INFINITE) == WAIT_OBJECT_0)
	{
		while (TakeRequest(request, ticket))
		{
			const DWORD began = GetTickCount();
			void* const track = LoadOrNothing(request);
			LOG("TrackLoader: %s %s in %lu ms", request.path, track != nullptr ? "ready" : "not loaded",
				GetTickCount() - began);

			if (!CompleteRequest(ticket, track))
				Destroy(track);
		}
	}

	return 0;
}

bool StartWorker()
{
	if (g_wake != nullptr)
		return true;

	g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	if (g_wake == nullptr)
		return false;

	const HANDLE thread = CreateThread(nullptr, 0, &Worker, nullptr, 0, nullptr);
	if (thread == nullptr)
	{
		CloseHandle(g_wake);
		g_wake = nullptr;
		return false;
	}

	CloseHandle(thread);
	return true;
}

void Submit(const char* path, int loops, double loopStart)
{
	TrackRequest request = {};
	strncpy_s(request.path, path, _TRUNCATE);
	request.loops = loops;
	request.loopStart = loopStart;

	AcquireSRWLockExclusive(&g_lock);
	void* const replaced = g_loads.Submit(request);
	ReleaseSRWLockExclusive(&g_lock);

	Destroy(replaced);
	SetEvent(g_wake);
}

void* __stdcall LoadOrDefer(const char* path, int loops, double loopStart)
{
	if (!t_deferNext)
		return CallLoad(path, loops, loopStart);

	t_deferNext = false;
	Submit(path, loops, loopStart);
	return nullptr;
}

// The game passes the loop start in xmm3, which no standard calling convention does.
__declspec(naked) void HookedLoad()
{
	__asm
	{
		sub esp, 8
		movsd qword ptr [esp], xmm3
		push dword ptr [esp + 16]
		push dword ptr [esp + 16]
		call LoadOrDefer
		ret 8
	}
}

std::vector<uint8_t*> LockCalls(uint8_t* function, size_t length, const char* import)
{
	const uint8_t* const slot = ImageScanner::ImportSlot("KERNEL32.dll", import);
	std::vector<uint8_t*> calls;
	if (slot == nullptr)
		return calls;

	const auto target = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot));

	for (size_t i = 0; i + kLockCallBytes <= length; ++i)
	{
		uint8_t* const at = function + i;
		if (at[0] == Music::kPushImm32 && at[5] == Music::kCallIndirect[0] && at[6] == Music::kCallIndirect[1] &&
			ImageScanner::ReadDword(at + 7) == target)
		{
			calls.push_back(at);
		}
	}

	return calls;
}

bool SameLock(const std::vector<uint8_t*>& calls)
{
	for (const uint8_t* call : calls)
	{
		if (std::memcmp(call + 1, calls.front() + 1, sizeof(uint32_t)) != 0)
			return false;
	}

	return true;
}

// Measured 96 to 264 ms per track with the sound lock held, and any effect started meanwhile waits for it.
// Nobody else sees the track before the function returns. A file that is neither WAV nor OGG also left it locked.
bool RemoveLock(uint8_t* load)
{
	const size_t length = ImageScanner::FunctionLength(load);
	std::vector<uint8_t*> calls = LockCalls(load, length, "EnterCriticalSection");
	const std::vector<uint8_t*> leaves = LockCalls(load, length, "LeaveCriticalSection");

	if (calls.size() != kEnterCalls || leaves.size() != kLeaveCalls)
		return false;

	calls.insert(calls.end(), leaves.begin(), leaves.end());
	if (!SameLock(calls))
		return false;

	uint8_t nothing[kLockCallBytes] = {};
	std::memset(nothing, Music::kNop, sizeof(nothing));
	uint8_t original[kEnterCalls + kLeaveCalls][kLockCallBytes] = {};

	for (size_t i = 0; i < calls.size(); ++i)
	{
		std::memcpy(original[i], calls[i], kLockCallBytes);
		if (CodePatch::Write(calls[i], nothing, sizeof(nothing)))
			continue;

		while (i-- > 0)
			CodePatch::Write(calls[i], original[i], kLockCallBytes);
		return false;
	}

	return true;
}

template <size_t N>
bool Contains(const uint8_t* function, const uint8_t (&bytes)[N])
{
	return ImageScanner::Contains(function, ImageScanner::FunctionLength(function), bytes, N);
}

bool HookLoad(const MusicAddresses& addresses)
{
	if (addresses.destroy == nullptr || addresses.stream == 0 ||
		!Contains(addresses.load, Music::kLoadTrackReturn) || !Contains(addresses.destroy, Music::kDestroyTrackReturn))
	{
		return false;
	}

	g_destroy = reinterpret_cast<DestroyTrack_t>(addresses.destroy);
	return HookManager::CreateHook(addresses.load, reinterpret_cast<void*>(&HookedLoad), &g_load, "LoadTrack");
}

}

bool TrackLoader::Install(const MusicAddresses& addresses)
{
	if (addresses.load == nullptr || Compat::SafeMode())
	{
		LOG("TrackLoader: off, tracks load the game's way");
		return false;
	}

	const bool unlocked = RemoveLock(addresses.load);
	const bool hooked = HookLoad(addresses);
	LOG("TrackLoader: sound effects %s a loading track, Play %s", unlocked ? "no longer wait for" : "still wait for",
		hooked ? "loads in the background" : "loads on the game thread");
	return unlocked && hooked;
}

bool TrackLoader::CanDefer()
{
	return g_load != nullptr && StartWorker();
}

void TrackLoader::DeferNext(bool defer)
{
	t_deferNext = defer;
}

bool TrackLoader::IsLoading()
{
	AcquireSRWLockShared(&g_lock);
	const bool loading = g_loads.IsLoading();
	ReleaseSRWLockShared(&g_lock);
	return loading;
}

void* TrackLoader::Collect()
{
	AcquireSRWLockExclusive(&g_lock);
	void* const track = g_loads.Collect();
	ReleaseSRWLockExclusive(&g_lock);
	return track;
}

void TrackLoader::Cancel()
{
	AcquireSRWLockExclusive(&g_lock);
	void* const track = g_loads.Cancel();
	ReleaseSRWLockExclusive(&g_lock);

	Destroy(track);
}
