#include "Core/logger.h"

#include "Core/LogFile.h"
#include "Core/LogLevelRule.h"
#include "Core/LogRetention.h"
#include "Core/utils.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>

namespace {

constexpr size_t kHistoryCapacity = 2048;
constexpr DWORD kFlushMs = 250;

LogFile g_file;
LogRing g_history(kHistoryCapacity);
HANDLE g_stop = nullptr;

DWORD WINAPI FlushQueuedLines(LPVOID)
{
	while (WaitForSingleObject(g_stop, kFlushMs) == WAIT_TIMEOUT)
		g_file.Flush();

	return 0;
}

void StartFlushing()
{
	g_stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	if (g_stop == nullptr)
		return;

	const HANDLE thread = CreateThread(nullptr, 0, &FlushQueuedLines, nullptr, 0, nullptr);
	if (thread == nullptr)
		return;

	SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
	CloseHandle(thread);
}

std::string NewLogPath(const std::string& folder)
{
	SYSTEMTIME now = {};
	GetLocalTime(&now);

	char name[64] = {};
	sprintf_s(name, "MBTL_IM_%04u%02u%02u_%02u%02u%02u.log", now.wYear, now.wMonth, now.wDay, now.wHour,
		now.wMinute, now.wSecond);

	return folder + "\\" + name;
}

}

void OpenLogger()
{
	if (g_file.IsOpen())
		return;

	const std::string folder = GetModRootPath("Logs");
	FILETIME now = {};
	GetSystemTimeAsFileTime(&now);

	CreateDirectoryTree(folder);
	const int deleted = LogRetention::DeleteExpired(folder, now);

	if (!g_file.Open(NewLogPath(folder)))
		return;

	StartFlushing();

	if (deleted > 0)
		LOG("Logs: %d file(s) older than %d days deleted", deleted, LogRetention::kDaysKept);
}

void CloseLogger()
{
	if (g_stop != nullptr)
		SetEvent(g_stop);

	g_file.Close();
}

bool LoggerEnabled()
{
	return g_file.IsOpen();
}

bool IsLogFull()
{
	return g_file.IsFull();
}

unsigned GetDroppedLogLines()
{
	return g_file.Dropped();
}

std::string GetLogFilePath()
{
	return g_file.Path();
}

const LogRing& GetLogHistory()
{
	return g_history;
}

void WriteLog(const char* format, ...)
{
	if (format == nullptr)
		return;

	char message[LogFile::kLineBytes] = {};
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);

	SYSTEMTIME now;
	GetLocalTime(&now);
	const uint32_t msOfDay = static_cast<uint32_t>(
		((now.wHour * 60u + now.wMinute) * 60u + now.wSecond) * 1000u + now.wMilliseconds);

	g_history.Push(LogLevelRule::Classify(message), msOfDay, message);
	g_file.Write(message);
}

void QueueLogLine(const char* text)
{
	g_file.Queue(text);
}
