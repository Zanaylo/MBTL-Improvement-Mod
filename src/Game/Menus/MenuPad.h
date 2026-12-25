#pragma once

#include <cstddef>
#include <cstdint>

namespace MenuPad
{
	struct State
	{
		int vertical = 0;
		int horizontal = 0;
		bool confirm = false;
		bool cancel = false;
		bool openMenu = false;
		bool delay = false;
	};

	bool Resolve(const uint8_t* updateInputFn, size_t length);
	bool Read(int player, State& out);
}
