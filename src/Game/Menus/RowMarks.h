#pragma once

#include <cstddef>

struct RowMarks
{
	struct Texts
	{
		bool checked = false;
		char delay[16] = {};
	};

	bool checked = false;
	int delay = 0;
	bool editing = false;

	void Format(const char* label, char* out, size_t size) const;
	static Texts Strip(char* word);
};
