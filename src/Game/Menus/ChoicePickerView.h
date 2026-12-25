#pragma once

#include "Game/Menus/ChoicePicker.h"

struct ImDrawList;

struct ChoicePickerView
{
	bool open = false;
	int count = 0;
	int first = 0;
	int selected = 0;
	int rows = 0;
	char title[96] = {};
	char choices[ChoicePicker::kVisibleRows][96] = {};

	void Draw(ImDrawList* draw, float width, float height) const;
};
