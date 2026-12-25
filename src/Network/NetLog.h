#pragma once

#include <cstdarg>

namespace NetLog
{
	bool IsEnabled();

	void Write(const char* format, ...);
	void WriteV(const char* prefix, const char* format, va_list args);
}
