#include "Core/logger.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Core/utils.h"
#include "Network/GgpoLogCapture.h"
#include "Network/NetLog.h"

#include <windows.h>
#include <share.h>

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr size_t kKeptLogs = 5;
constexpr size_t kFileLimit = 2 * 1024 * 1024;
constexpr size_t kLineBytes = 2048;
constexpr size_t kHistoryCapacity = 2048;

CRITICAL_SECTION g_lock;
bool g_lockReady = false;
FILE* g_file = nullptr;
std::string g_filePath;
size_t g_bytesWritten = 0;
bool g_fileCapped = false;
char g_lastLine[kLineBytes] = {};
unsigned g_repeats = 0;
LogRing g_history(kHistoryCapacity);

void EnsureLock()
{
	if (g_lockReady)
		return;

	InitializeCriticalSection(&g_lock);
	g_lockReady = true;
}

bool ContainsWordIgnoreCase(const char* text, const char* needle)
{
	const size_t len = std::strlen(needle);

	for (const char* p = text; *p != '\0'; ++p)
	{
		size_t i = 0;

		while (i < len && std::tolower(static_cast<unsigned char>(p[i])) == needle[i])
			++i;

		if (i == len)
			return true;
	}

	return false;
}

LogLevel ClassifyLine(const char* text)
{
	if (ContainsWordIgnoreCase(text, "fault") || ContainsWordIgnoreCase(text, "error") ||
		ContainsWordIgnoreCase(text, "failed"))
	{
		return LogLevel::Error;
	}

	if (ContainsWordIgnoreCase(text, "warn") || ContainsWordIgnoreCase(text, "could not") ||
		ContainsWordIgnoreCase(text, "unavailable") || ContainsWordIgnoreCase(text, "missing"))
	{
		return LogLevel::Warn;
	}

	return LogLevel::Info;
}

void PruneOldLogs(const std::string& folder)
{
	std::vector<std::string> names;
	WIN32_FIND_DATAA entry;
	const HANDLE search = FindFirstFileA((folder + "\\MBTL_IM_*.log").c_str(), &entry);
	if (search == INVALID_HANDLE_VALUE)
		return;

	do
	{
		if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			names.emplace_back(entry.cFileName);
	} while (FindNextFileA(search, &entry));

	FindClose(search);

	if (names.size() < kKeptLogs)
		return;

	std::sort(names.begin(), names.end());
	const size_t excess = names.size() - kKeptLogs + 1;
	for (size_t i = 0; i < excess; ++i)
		DeleteFileA((folder + "\\" + names[i]).c_str());
}

void FlushRepeats()
{
	if (g_repeats == 0 || !g_file)
		return;

	fprintf(g_file, "(the line above repeated %u more time%s)\n", g_repeats, g_repeats == 1 ? "" : "s");
	g_repeats = 0;
}

}

bool LoggerEnabled()
{
	return g_file != nullptr;
}

bool IsLoggingForced()
{
	return MBTL_IM_FORCE_LOGGING != 0;
}

std::string GetLogFilePath()
{
	EnsureLock();
	EnterCriticalSection(&g_lock);
	const std::string copy = g_filePath;
	LeaveCriticalSection(&g_lock);
	return copy;
}

const LogRing& GetLogHistory()
{
	return g_history;
}

void OpenLogger()
{
	EnsureLock();

	if (g_file)
		return;

	if (!MBTL_IM_FORCE_LOGGING && !g_settings.logging)
		return;

	const std::string folder = GetModRootPath("Logs");
	PruneOldLogs(folder);

	SYSTEMTIME now;
	GetLocalTime(&now);

	char name[64] = {};
	sprintf_s(name, "MBTL_IM_%04u%02u%02u_%02u%02u%02u.log", now.wYear, now.wMonth, now.wDay, now.wHour,
		now.wMinute, now.wSecond);

	const std::string fullPath = folder + "\\" + name;

	EnterCriticalSection(&g_lock);
	if (!g_file)
	{
		g_file = _fsopen(fullPath.c_str(), "w", _SH_DENYWR);
		g_filePath = g_file ? fullPath : "";
		g_bytesWritten = 0;
		g_fileCapped = false;
		g_lastLine[0] = '\0';
		g_repeats = 0;
	}
	LeaveCriticalSection(&g_lock);
}

void CloseLogger()
{
	if (!g_lockReady)
		return;

	EnterCriticalSection(&g_lock);
	if (g_file)
	{
		FlushRepeats();
		fclose(g_file);
		g_file = nullptr;
	}
	LeaveCriticalSection(&g_lock);
}

void SetLogging(bool enabled)
{
	if (IsLoggingForced())
		return;

	g_settings.logging = enabled;
	g_settings.netLog = enabled;
	g_settings.netLogGgpo = false;
	g_settings.logServedFiles = false;
	g_settings.logMissingFiles = false;
	Settings::SaveBool("Debug", "Logging", enabled);
	Settings::SaveBool("Netplay", "NetworkLog", enabled);
	Settings::SaveBool("Netplay", "CaptureGgpoLog", false);
	Settings::SaveBool("ModFiles", "LogServedFiles", false);
	Settings::SaveBool("ModFiles", "LogMissingFiles", false);

	if (enabled)
		OpenLogger();
	else
		CloseLogger();

	NetLog::SetEnabled(enabled);
	GgpoLogCapture::SetEnabled(false);
}

void WriteLog(const char* format, ...)
{
	if (format == nullptr)
		return;

	char message[kLineBytes] = {};
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);

	SYSTEMTIME now;
	GetLocalTime(&now);
	const uint32_t msOfDay = static_cast<uint32_t>(
		((now.wHour * 60u + now.wMinute) * 60u + now.wSecond) * 1000u + now.wMilliseconds);

	g_history.Push(ClassifyLine(message), msOfDay, message);

	if (!g_file)
		return;

	EnsureLock();
	EnterCriticalSection(&g_lock);

	if (!g_file || g_fileCapped)
	{
		LeaveCriticalSection(&g_lock);
		return;
	}

	if (std::strcmp(message, g_lastLine) == 0)
	{
		++g_repeats;
		LeaveCriticalSection(&g_lock);
		return;
	}

	FlushRepeats();
	strcpy_s(g_lastLine, message);

	const int written = fprintf(g_file, "[%02u:%02u:%02u.%03u] %s\n", now.wHour, now.wMinute, now.wSecond,
		now.wMilliseconds, message);
	if (written > 0)
		g_bytesWritten += static_cast<size_t>(written);

	if (g_bytesWritten >= kFileLimit)
	{
		fprintf(g_file, "[%02u:%02u:%02u.%03u] (log file reached 2 MB limit, stopping disk writes)\n",
			now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
		g_fileCapped = true;
	}
	fflush(g_file);

	LeaveCriticalSection(&g_lock);
}
