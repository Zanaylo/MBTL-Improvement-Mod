#include "Core/LogFile.h"

#include <share.h>

#include <cstring>

namespace {

class FileGuard
{
public:
	explicit FileGuard(CRITICAL_SECTION& lock) : m_lock(lock) { EnterCriticalSection(&m_lock); }
	~FileGuard() { LeaveCriticalSection(&m_lock); }

	FileGuard(const FileGuard&) = delete;
	FileGuard& operator=(const FileGuard&) = delete;

private:
	CRITICAL_SECTION& m_lock;
};

SYSTEMTIME LocalTime()
{
	SYSTEMTIME now = {};
	GetLocalTime(&now);
	return now;
}

}

LogFile::LogFile(size_t limitBytes)
	: m_limitBytes(limitBytes)
{
	InitializeCriticalSection(&m_fileLock);
}

LogFile::~LogFile()
{
	Close();
	DeleteCriticalSection(&m_fileLock);
}

bool LogFile::Open(const std::string& path)
{
	const FileGuard guard(m_fileLock);

	if (m_file != nullptr)
		return true;

	m_file = _fsopen(path.c_str(), "w", _SH_DENYWR);
	if (m_file == nullptr)
		return false;

	m_queue.reserve(kQueuedLines);
	m_batch.reserve(kQueuedLines);
	m_path = path;
	m_open = true;
	return true;
}

void LogFile::Close()
{
	const FileGuard guard(m_fileLock);

	if (m_file == nullptr)
		return;

	m_open = false;
	WriteQueue();
	WriteRepeats();
	fclose(m_file);
	m_file = nullptr;
}

void LogFile::Write(const char* text)
{
	if (!m_open)
		return;

	const FileGuard guard(m_fileLock);

	if (m_file == nullptr)
		return;

	WriteQueue();

	if (std::strcmp(text, m_lastLine) == 0)
	{
		++m_repeats;
		return;
	}

	WriteRepeats();
	strncpy_s(m_lastLine, text, _TRUNCATE);
	WriteLine(LocalTime(), text);
	fflush(m_file);
}

void LogFile::Queue(const char* text)
{
	if (!m_open || m_full)
		return;

	Record record = { LocalTime() };
	strncpy_s(record.text, text, _TRUNCATE);

	AcquireSRWLockExclusive(&m_queueLock);
	const bool hasRoom = m_queue.size() < kQueuedLines;

	if (hasRoom)
		m_queue.push_back(record);

	ReleaseSRWLockExclusive(&m_queueLock);

	if (!hasRoom)
		++m_dropped;
}

void LogFile::Flush()
{
	const FileGuard guard(m_fileLock);

	if (m_file != nullptr)
		WriteQueue();
}

std::string LogFile::Path() const
{
	const FileGuard guard(m_fileLock);
	return m_path;
}

void LogFile::TakeQueue()
{
	m_batch.clear();

	// On process exit Windows has already killed the other threads, and one of them may have died holding this lock.
	if (!m_open && !TryAcquireSRWLockExclusive(&m_queueLock))
		return;

	if (m_open)
		AcquireSRWLockExclusive(&m_queueLock);

	m_batch.swap(m_queue);
	ReleaseSRWLockExclusive(&m_queueLock);
}

void LogFile::WriteQueue()
{
	TakeQueue();

	const unsigned dropped = m_dropped;

	if (m_batch.empty() && dropped == m_reportedDropped)
		return;

	WriteRepeats();
	m_lastLine[0] = '\0';

	for (const Record& record : m_batch)
		WriteLine(record.time, record.text);

	if (dropped != m_reportedDropped)
	{
		fprintf(m_file, "(%u line(s) dropped so far, they came faster than the file was written)\n", dropped);
		m_reportedDropped = dropped;
	}

	fflush(m_file);
}

void LogFile::WriteRepeats()
{
	if (m_repeats == 0)
		return;

	if (!m_full)
		fprintf(m_file, "(the line above repeated %u more time%s)\n", m_repeats, m_repeats == 1 ? "" : "s");

	m_repeats = 0;
}

void LogFile::WriteLine(const SYSTEMTIME& time, const char* text)
{
	if (m_full)
		return;

	const int written = fprintf(m_file, "[%02u:%02u:%02u.%03u] %s\n", time.wHour, time.wMinute, time.wSecond,
		time.wMilliseconds, text);

	if (written > 0)
		m_written += static_cast<size_t>(written);

	if (m_written < m_limitBytes)
		return;

	fprintf(m_file, "(the log reached its size limit, nothing more is written this session)\n");
	m_full = true;
}
