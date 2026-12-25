#include "Network/NetLog.h"

#include "Core/LogFile.h"
#include "Core/logger.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

bool NetLog::IsEnabled()
{
	return LoggerEnabled() && !IsLogFull();
}

void NetLog::Write(const char* format, ...)
{
	va_list args;
	va_start(args, format);
	WriteV("", format, args);
	va_end(args);
}

void NetLog::WriteV(const char* prefix, const char* format, va_list args)
{
	if (!IsEnabled() || format == nullptr)
		return;

	char text[LogFile::kQueuedLineBytes] = {};
	_snprintf_s(text, _TRUNCATE, "net %5lu | %s", GetCurrentThreadId(), prefix);

	const size_t used = strlen(text);
	_vsnprintf_s(text + used, sizeof(text) - used, _TRUNCATE, format, args);

	const size_t length = strlen(text);

	if (text[length - 1] == '\n')
		text[length - 1] = 0;

	QueueLogLine(text);
}
