#include "Stages/StageFields.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Hooks/HookManager.h"
#include "Stages/StageSettings.h"
#include "Stages/StageTable.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

namespace {

using StageFields::Id;
using StageFields::Value;

constexpr const char* kSection = "StageValues";
constexpr const char* kUnavailable = "The game's stage values were not found in this game version.";

struct Field
{
	const char* key;
	uint16_t at;
	uint8_t parts;
	bool real;
	float least;
	float most;
};

constexpr Field kFields[] = {
	{ "Scale", 0x6C, 3, true, 0.0f, 1000.0f },
	{ "Position", 0x78, 3, true, -100000.0f, 100000.0f },
	{ "FOV", 0x84, 1, true, 1.0f, 150.0f },
	{ "VanishingPoint", 0x88, 1, true, -2.0f, 2.0f },
	{ "ViewRotationX", 0x8C, 1, true, -90.0f, 90.0f },
	{ "ViewRotationY", 0x90, 1, true, -180.0f, 180.0f },
	{ "ViewGrid", 0xEC, 1, false, 0.0f, 1.0f },
	{ "IsFog", 0x98, 1, false, 0.0f, 1.0f },
	{ "FogStart", 0x9C, 1, true, -1000.0f, 10000.0f },
	{ "FogEnd", 0xA0, 1, true, 0.0f, 10000.0f },
	{ "FogColor", 0xA4, 4, true, 0.0f, 1.0f },
	{ "MSAA", 0xF0, 1, false, 0.0f, 16.0f },
	{ "IsBloom", 0xB4, 1, false, 0.0f, 1.0f },
	{ "ShadowLightType", 0xFC, 1, false, -1.0f, 1.0f },
	{ "ShadowReflexColor", 0x1E4, 4, true, 0.0f, 1.0f },
	{ "ShadowScale", 0x224, 1, true, 0.0f, 2.0f },
	{ "ShadowAlpha", 0x228, 1, true, 0.0f, 1.0f },
	{ "BGBloomEnable", 0xB8, 1, false, 0.0f, 1.0f },
	{ "BGBloomBlightness", 0xBC, 1, true, 0.0f, 2.0f },
	{ "BGBloomPower", 0xC0, 1, true, 0.1f, 5.0f },
	{ "BGBloomBiassR", 0xC4, 1, true, 0.0f, 5.0f },
	{ "BGBloomBiassG", 0xC8, 1, true, 0.0f, 5.0f },
	{ "BGBloomBiassB", 0xCC, 1, true, 0.0f, 5.0f },
	{ "BGBloomBlurRadius", 0xD0, 1, true, 0.0f, 10.0f },
	{ "BGBloomTextureSize", 0xD4, 1, false, 64.0f, 1024.0f },
	{ "BGBloomAlpha", 0xD8, 1, true, 0.0f, 1.0f },
	{ "BGTinyFXAAEnable", 0xDC, 1, false, 0.0f, 1.0f },
	{ "BGTinyFXAAThreshold", 0xE0, 1, true, 0.0f, 1.0f },
	{ "BGTinyFXAALerpT", 0xE4, 1, true, 0.0f, 1.0f },
};

static_assert(sizeof(kFields) / sizeof(kFields[0]) == StageFields::Field_COUNT, "every field has its place in the record");

using Values = std::array<Value, StageFields::Field_COUNT>;

struct Stage
{
	uintptr_t record;
	Values shipped;
	Values wanted;
	std::bitset<StageFields::Field_COUNT> edited;
};

using ReadList_t = int(__fastcall*)(int, int);

ReadList_t oReadList = nullptr;
std::mutex g_lock;
std::map<int, Stage> g_stages;
bool g_hooked = false;


float Unpacked(uint32_t raw, bool real)
{
	if (!real)
		return static_cast<float>(static_cast<int32_t>(raw));

	float value = 0.0f;
	std::memcpy(&value, &raw, sizeof(value));
	return value;
}

uint32_t Packed(float value, bool real)
{
	if (!real)
		return static_cast<uint32_t>(static_cast<int32_t>(std::lround(value)));

	uint32_t raw = 0;
	std::memcpy(&raw, &value, sizeof(raw));
	return raw;
}

bool Finite(const Field& field, const Value& value)
{
	return std::all_of(value.part, value.part + field.parts, [](float part) { return std::isfinite(part); });
}

bool Same(const Field& field, const Value& one, const Value& other)
{
	return std::equal(one.part, one.part + field.parts, other.part);
}

Value Held(const Field& field, const Value& value)
{
	Value held = {};

	for (int i = 0; i < field.parts; ++i)
		held.part[i] = std::clamp(value.part[i], field.least, field.most);

	return held;
}

bool ReadRecord(uintptr_t record, const Field& field, Value& out)
{
	uint32_t raw[StageFields::kMostParts] = {};

	if (!TryReadMemory(raw, reinterpret_cast<const void*>(record + field.at), field.parts * sizeof(uint32_t)))
		return false;

	out = {};

	for (int i = 0; i < field.parts; ++i)
		out.part[i] = Unpacked(raw[i], field.real);

	return Finite(field, out);
}

void WriteRecord(uintptr_t record, const Field& field, const Value& value)
{
	uint32_t raw[StageFields::kMostParts] = {};

	for (int i = 0; i < field.parts; ++i)
		raw[i] = Packed(value.part[i], field.real);

	TryWriteMemory(reinterpret_cast<void*>(record + field.at), raw, field.parts * sizeof(uint32_t));
}

std::string Text(const Field& field, const Value& value)
{
	std::string text;

	for (int i = 0; i < field.parts; ++i)
	{
		char part[32] = {};
		sprintf_s(part, "%.4f", value.part[i]);

		std::string trimmed = part;
		trimmed.erase(trimmed.find_last_not_of('0') + 1);

		if (trimmed.back() == '.')
			trimmed.pop_back();

		text += (i == 0 ? "" : ",") + trimmed;
	}

	return text;
}

bool Parse(const Field& field, const std::string& text, Value& out)
{
	const char* at = text.c_str();
	out = {};

	for (int i = 0; i < field.parts; ++i)
	{
		char* end = nullptr;
		out.part[i] = strtof(at, &end);

		if (end == at)
			return false;

		at = *end == ',' ? end + 1 : end;
	}

	return Finite(field, out);
}

void Recall(int number, Stage& stage)
{
	for (int i = 0; i < StageFields::Field_COUNT; ++i)
	{
		const Field& field = kFields[i];
		Value stored = {};

		if (!Parse(field, StageSettings::Read(number, kSection, field.key), stored))
			continue;

		stage.wanted[i] = Held(field, stored);
		stage.edited.set(i);
		WriteRecord(stage.record, field, stage.wanted[i]);
	}
}

Stage* Learned(int number)
{
	const auto known = g_stages.find(number);

	if (known != g_stages.end())
		return &known->second;

	Stage stage = {};
	stage.record = StageTable::RecordAt(number);

	if (stage.record == 0)
		return nullptr;

	for (int i = 0; i < StageFields::Field_COUNT; ++i)
	{
		if (!ReadRecord(stage.record, kFields[i], stage.shipped[i]))
			return nullptr;
	}

	stage.wanted = stage.shipped;
	Recall(number, stage);

	return &g_stages.emplace(number, stage).first->second;
}

void PutBack(int number, Stage& stage, Id id)
{
	if (!stage.edited.test(id))
		return;

	stage.edited.reset(id);
	stage.wanted[id] = stage.shipped[id];

	WriteRecord(stage.record, kFields[id], stage.shipped[id]);
	StageSettings::Write(number, kSection, kFields[id].key, std::string());
}

int __fastcall HookedReadList(int first, int second)
{
	const int result = oReadList(first, second);
	StageFields::OnListRead();

	return result;
}

}

void StageFields::Install()
{
	g_hooked = StageTable::ListReader() != nullptr && HookManager::CreateHook(StageTable::ListReader(),
		reinterpret_cast<void*>(&HookedReadList), reinterpret_cast<void**>(&oReadList), "stage list reader");

	LOG("StageFields: %s", g_hooked ? "ready" : kUnavailable);
}

void StageFields::OnListRead()
{
	std::lock_guard<std::mutex> guard(g_lock);

	StageSettings::Flush();
	g_stages.clear();

	size_t edited = 0;

	for (int number = 0; number < StageTable::Numbers(); ++number)
	{
		const Stage* const stage = StageSettings::Exists(number) ? Learned(number) : nullptr;
		edited += stage != nullptr ? stage->edited.count() : 0;
	}

	LOG("StageFields: the game read its stage list on thread %lu, stage 1 is %s, %u value(s) of %u stage(s) changed",
		GetCurrentThreadId(), StageTable::RecordAt(1) != 0 ? "there" : "missing", static_cast<unsigned>(edited),
		static_cast<unsigned>(g_stages.size()));
}

bool StageFields::IsAvailable()
{
	return g_hooked;
}

const char* StageFields::StatusText()
{
	return g_hooked ? "" : kUnavailable;
}

StageFields::Range StageFields::RangeOf(Id id)
{
	return { kFields[id].least, kFields[id].most };
}

int StageFields::PartsOf(Id id)
{
	return kFields[id].parts;
}

bool StageFields::Of(int stage, Id id, Value& out)
{
	std::lock_guard<std::mutex> guard(g_lock);
	const Stage* const known = Learned(stage);

	if (known == nullptr)
		return false;

	out = known->wanted[id];
	return true;
}

bool StageFields::Shipped(int stage, Id id, Value& out)
{
	std::lock_guard<std::mutex> guard(g_lock);
	const Stage* const known = Learned(stage);

	if (known == nullptr)
		return false;

	out = known->shipped[id];
	return true;
}

bool StageFields::Edited(int stage, Id id)
{
	std::lock_guard<std::mutex> guard(g_lock);
	const Stage* const known = Learned(stage);

	return known != nullptr && known->edited.test(id);
}

void StageFields::Set(int stage, Id id, const Value& value)
{
	std::lock_guard<std::mutex> guard(g_lock);
	Stage* const known = Learned(stage);
	const Field& field = kFields[id];

	if (known == nullptr || !Finite(field, value))
		return;

	const Value held = Held(field, value);

	if (Same(field, held, known->shipped[id]))
	{
		PutBack(stage, *known, id);
		return;
	}

	known->wanted[id] = held;
	known->edited.set(id);

	WriteRecord(known->record, field, held);
	StageSettings::Write(stage, kSection, field.key, Text(field, held));
}

void StageFields::Reset(int stage, Id id)
{
	std::lock_guard<std::mutex> guard(g_lock);
	Stage* const known = Learned(stage);

	if (known != nullptr)
		PutBack(stage, *known, id);
}
