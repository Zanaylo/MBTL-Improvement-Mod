#pragma once

#include <cstddef>
#include <cstdint>

namespace Device11
{
	namespace OwnMethods
	{
		extern volatile uint32_t g_mark;

		void Register(const void* object, size_t count);
		bool Contains(const void* address);
	}

	// The linker folds methods with the same code into one and turns short ones into a jump: a hook on one of them then
	// caught other classes too.
	inline void KeepSeparate(uint32_t mark)
	{
		OwnMethods::g_mark = mark;
	}
}
