#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace ImportPatch
{
	bool Replace(HMODULE module, const char* dllName, const char* functionName, void* replacement,
		void** outOriginal);
}
