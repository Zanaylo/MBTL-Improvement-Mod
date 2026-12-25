#pragma once

#include <cstdint>

struct MenuItem
{
	uint32_t head;
	const char* word;
	const char* info;
	int id;
	int type;
	uint32_t colour;
	int shown;
	int maximum;
	int gauge;
	int current;
	MenuItem** choicesBegin;
	MenuItem** choicesEnd;
	MenuItem** choicesCapacity;
};

static_assert(sizeof(MenuItem) == 0x34, "MBTL menu item is 0x34 bytes");

struct GameVector
{
	void** begin;
	void** end;
	void** capacity;

	int Count() const
	{
		return begin == nullptr || end < begin ? 0 : static_cast<int>(end - begin);
	}
};

static_assert(sizeof(GameVector) == 0x0C, "GameVector is 12 bytes");

namespace MenuItems
{
	constexpr int kNoId = -1;
	constexpr int kMaxChoices = 24;

	using Push_t = void(__fastcall*)(void* vec, void* unused, const MenuItem* item);

	struct Spec
	{
		int id;
		const char* word;
		const char* info;
		const char* const* choices;
		int choiceCount;
		int value;
		bool action;
		bool enabled = true;
		int choicesOf = kNoId;
		bool moved = false;
	};

	MenuItem Blank();
	bool Push(Push_t push, GameVector& items, const MenuItem& item);
	bool Append(Push_t push, GameVector& items, const Spec& spec);
	bool AppendLike(Push_t push, GameVector& items, const MenuItem& source, const Spec& spec);
	bool Rename(MenuItem& item, const char* word);
	int ChoiceIndexOf(const MenuItem& item, int choiceId);
}
