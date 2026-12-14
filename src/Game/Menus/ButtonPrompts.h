#pragma once

#include <cstddef>

namespace ButtonPrompts
{
	enum Mode
	{
		Mode_Automatic,
		Mode_Controller,
		Mode_Keyboard,
		Mode_Both,
		Mode_Count
	};

	bool Install();
	void OnFrame();
	void PageKeyLabel(int direction, char* out, size_t capacity);

	const char* StatusText();
}
