#pragma once

namespace LoadShortcut
{
	struct Direction
	{
		int lever;
		const char* name;
	};

	constexpr int kDirections = 9;

	const Direction& At(int index);
	int Selected();
	void Select(int index);
}
