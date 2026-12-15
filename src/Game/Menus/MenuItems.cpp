#include "Game/Menus/MenuItems.h"

#include "Game/GameOffsets.h"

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
