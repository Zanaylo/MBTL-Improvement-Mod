#include "Training/StopTime.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <windows.h>

namespace {

namespace Battle = GameOffsets::Battle;

using SetStopTimeAll_t = void(__fastcall*)(void* battleObject, void* unusedEdx, int frames);

constexpr int kMaxQueueEntries = 256;

SetStopTimeAll_t g_setStopTimeAll = nullptr;
void* g_battleObject = nullptr;
bool g_initialized = false;

uint64_t g_applyCount = 0;
uint64_t g_rejectCount = 0;
const char* g_lastRejectReason = "";
volatile LONG g_requestedFrames = -1;

struct QueueView
{
	uintptr_t begin;
	uintptr_t end;
	uintptr_t capacity;
	int count;
};

bool Resolve(SetStopTimeAll_t& outSetter, void*& outObject)
{
	outSetter = nullptr;
	outObject = nullptr;

	const uint8_t* const native = ImageScanner::NativeFunction(Battle::kSetStopTimeAllNative);
	if (!native)
	{
		LOG("StopTime: script native %s not found", Battle::kSetStopTimeAllNative);
		return false;
	}

	const size_t length = ImageScanner::FunctionLength(native);
	int matches = 0;
	SetStopTimeAll_t foundSetter = nullptr;
	void* foundObject = nullptr;

	for (size_t i = 0; i + 10 <= length; ++i)
	{
		if (native[i] != Battle::kLoadEcxImm || native[i + 5] != Battle::kCallRel)
			continue;

		const uintptr_t obj = ImageScanner::ReadDword(native + i + 1);
		if (!ImageScanner::InData(obj))
			continue;

		uint8_t* const target = ImageScanner::CallTargetOf(native + i + 5);
		if (!target || !ImageScanner::ReturnsWith(target, Battle::kStopTimeStackBytes))
			continue;

		foundObject = reinterpret_cast<void*>(obj);
		foundSetter = reinterpret_cast<SetStopTimeAll_t>(target);
		++matches;
	}

	if (matches != 1)
	{
		LOG("StopTime: expected 1 SetStopTimeAll target, found %d", matches);
		return false;
	}

	outSetter = foundSetter;
	outObject = foundObject;
	return true;
}

bool ReadQueue(QueueView& out)
{
	if (g_battleObject == nullptr)
		return false;

	uint32_t fields[3] = {};
	if (!TryReadMemory(fields, reinterpret_cast<const uint8_t*>(g_battleObject) + Battle::kStopQueueBegin, sizeof(fields)))
		return false;

	out.begin = fields[0];
	out.end = fields[1];
	out.capacity = fields[2];

	if (out.begin == 0 || out.end < out.begin || out.capacity < out.end)
		return false;

	const uintptr_t span = out.end - out.begin;
	if (span % Battle::kStopMessageSize != 0)
		return false;

	out.count = static_cast<int>(span / Battle::kStopMessageSize);
	return out.count <= kMaxQueueEntries;
}

bool CanApply()
{
	if (g_setStopTimeAll == nullptr || g_battleObject == nullptr)
	{
		g_lastRejectReason = "not initialised";
		return false;
	}

	QueueView view = {};
	if (!ReadQueue(view))
	{
		g_lastRejectReason = "queue not built or out of range";
		return false;
	}

	g_lastRejectReason = "";
	return true;
}

}

bool StopTime::Initialize()
{
	if (g_initialized)
		return IsAvailable();

	g_initialized = true;

	Resolve(g_setStopTimeAll, g_battleObject);

	Anchors::Record("Stop time setter", reinterpret_cast<uintptr_t>(g_setStopTimeAll), "hitstun pause mode");
	Anchors::Record("Stop time object", reinterpret_cast<uintptr_t>(g_battleObject), "hitstun pause queue");

	LOG("StopTime: setter 0x%p, battle object 0x%p",
		reinterpret_cast<void*>(g_setStopTimeAll), g_battleObject);
	return IsAvailable();
}

bool StopTime::IsAvailable()
{
	return g_setStopTimeAll != nullptr && g_battleObject != nullptr;
}

bool StopTime::ApplyAll(int frames)
{
	if (!CanApply())
	{
		++g_rejectCount;
		return false;
	}

	g_setStopTimeAll(g_battleObject, nullptr, frames);
	++g_applyCount;
	return true;
}

void StopTime::RequestOneShot(int frames)
{
	InterlockedExchange(&g_requestedFrames, frames < 0 ? 0 : frames);
}

void StopTime::ServiceRequest()
{
	const LONG frames = InterlockedExchange(&g_requestedFrames, -1);
	if (frames < 0)
		return;

	ApplyAll(static_cast<int>(frames));
}

uint64_t StopTime::GetApplyCount()
{
	return g_applyCount;
}

uint64_t StopTime::GetRejectCount()
{
	return g_rejectCount;
}

const char* StopTime::GetLastRejectReason()
{
	return g_lastRejectReason;
}
