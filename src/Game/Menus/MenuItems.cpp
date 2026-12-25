#include "Game/Menus/MenuItems.h"

#include "Game/GameOffsets.h"

#include <Windows.h>

#include <cstring>

namespace {

namespace MenuOff = GameOffsets::TrainingMenu;

}

MenuItem MenuItems::Blank()
{
	MenuItem item = {};
	item.id = kNoId;
	item.colour = MenuOff::kDefaultColour;
	item.shown = 1;
	return item;
}

bool MenuItems::Push(Push_t push, GameVector& items, const MenuItem& item)
{
	if (push == nullptr)
		return false;

	const int before = items.Count();
	push(&items, nullptr, &item);
	return items.Count() == before + 1;
}

bool MenuItems::Append(Push_t push, GameVector& items, const Spec& spec)
{
	const int wanted = spec.action ? 0 : spec.choiceCount;
	const int count = wanted < kMaxChoices ? wanted : kMaxChoices;

	MenuItem choices[kMaxChoices] = {};
	MenuItem* pointers[kMaxChoices] = {};

	for (int i = 0; i < count; ++i)
	{
		choices[i] = Blank();
		choices[i].word = spec.choices[i];
		choices[i].id = i;
		pointers[i] = &choices[i];
	}

	MenuItem item = Blank();
	item.word = spec.word;
	item.info = spec.info;
	item.id = spec.id;
	item.type = spec.action ? MenuOff::kItemTypeAction : MenuOff::kItemTypeList;
	item.shown = spec.enabled ? 1 : 0;
	item.current = spec.value >= 0 && spec.value < count ? spec.value : 0;
	item.choicesBegin = count > 0 ? pointers : nullptr;
	item.choicesEnd = count > 0 ? pointers + count : nullptr;
	item.choicesCapacity = count > 0 ? pointers + count : nullptr;

	return Push(push, items, item);
}

bool MenuItems::AppendLike(Push_t push, GameVector& items, const MenuItem& source, const Spec& spec)
{
	MenuItem item = Blank();
	item.word = spec.word;
	item.info = spec.info;
	item.id = spec.id;
	item.type = MenuOff::kItemTypeList;
	item.shown = spec.enabled ? 1 : 0;
	item.choicesBegin = source.choicesBegin;
	item.choicesEnd = source.choicesEnd;
	item.choicesCapacity = source.choicesEnd;

	const int current = ChoiceIndexOf(source, spec.value);
	item.current = current == kNoId ? 0 : current;
	return Push(push, items, item);
}

// The game copies its menu words with malloc and frees them with the menu; its runtime and the mod's both use the process heap.
bool MenuItems::Rename(MenuItem& item, const char* word)
{
	const HANDLE heap = GetProcessHeap();
	if (item.word == nullptr || !HeapValidate(heap, 0, item.word))
		return false;

	const size_t size = std::strlen(word) + 1;
	void* const renamed = HeapAlloc(heap, 0, size);
	if (renamed == nullptr)
		return false;

	std::memcpy(renamed, word, size);
	HeapFree(heap, 0, const_cast<char*>(item.word));
	item.word = static_cast<const char*>(renamed);
	return true;
}

int MenuItems::ChoiceIndexOf(const MenuItem& item, int choiceId)
{
	for (MenuItem** at = item.choicesBegin; at != nullptr && at < item.choicesEnd; ++at)
	{
		if (*at != nullptr && (*at)->id == choiceId)
			return static_cast<int>(at - item.choicesBegin);
	}

	return kNoId;
}
