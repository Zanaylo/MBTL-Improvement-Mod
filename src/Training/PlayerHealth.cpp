#include "Training/PlayerHealth.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"

#include <windows.h>

namespace {

namespace Chara = GameOffsets::Meter::Chara;

constexpr uintptr_t kMinPtr = 0x10000;
constexpr size_t kStatusRecordVTableSlot = 8;
constexpr uintptr_t kHpFirstSegment = 0x10;
constexpr int kHpSegments = 5;

using GetStatusRecord_t = const void*(__fastcall*)(void* self, void* unused);

const void* QueryStatusRecord(uintptr_t chara)
{
	if (chara < kMinPtr)
		return nullptr;

	const void* record = nullptr;

	__try
	{
		void* const self = reinterpret_cast<void*>(chara);
		void** const vtable = *reinterpret_cast<void***>(self);
		if (vtable != nullptr && vtable[kStatusRecordVTableSlot] != nullptr)
			record = reinterpret_cast<GetStatusRecord_t>(vtable[kStatusRecordVTableSlot])(self, nullptr);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		record = nullptr;
	}

	return record;
}

bool ReadMaxHp(const void* record, int& out)
{
	const uintptr_t addr = reinterpret_cast<uintptr_t>(record);
	if (addr < kMinPtr)
		return false;

	int32_t segments[kHpSegments] = {};
	if (!TryReadMemory(segments, reinterpret_cast<const uint8_t*>(record) + kHpFirstSegment, sizeof(segments)))
		return false;

	int total = 0;
	for (int i = 0; i < kHpSegments; ++i)
		total += segments[i];

	if (total <= 0 || total > 100000)
		return false;

	out = total;
	return true;
}

}

bool PlayerHealth::Read(uintptr_t chara, Health& out)
{
	if (chara < kMinPtr)
		return false;

	int32_t current = 0;
	int32_t trailing = 0;

	if (!TryRead(chara + Chara::kHp, current) || !TryRead(chara + Chara::kHpTrailing, trailing))
		return false;

	int maxHp = 0;
	if (!ReadMaxHp(QueryStatusRecord(chara), maxHp))
		return false;

	if (current < 0)
		current = 0;

	if (trailing < current)
		trailing = current;

	if (current > maxHp || trailing > maxHp)
		return false;

	out.current = current;
	out.trailing = trailing;
	out.max = maxHp;
	return true;
}
