#pragma once

#include <cstdint>

namespace ColourSelectMap
{
	struct Addresses
	{
		uint8_t* input = nullptr;
		uint8_t* list = nullptr;
		uint8_t* window = nullptr;
		uint8_t* text = nullptr;

		uintptr_t sides = 0;
		uintptr_t screen = 0;
		uintptr_t windows = 0;
		uintptr_t previews = 0;
		uintptr_t nameIndex = 0;
		uintptr_t nameTable = 0;
	};

	bool Initialize();
	const Addresses& Get();

	int* Chara(int side);
	int* Colour(int side);
	int* SecondRow(int side);
	uintptr_t Window(int side);
	uintptr_t PreviewOwner(int side, int member);

	uint8_t* NameSwatch(int picked, int colour, int swatch);
}
