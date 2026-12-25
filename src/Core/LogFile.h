#pragma once

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

class LogFile
{
public:
	static constexpr size_t kQueuedLines = 4096;
	static constexpr size_t kQueuedLineBytes = 256;
	static constexpr size_t kLineBytes = 2048;
	static constexpr size_t kDefaultLimit = 20 * 1024 * 1024;

	explicit LogFile(size_t limitBytes = kDefaultLimit);
	~LogFile();

	LogFile(const LogFile&) = delete;
	LogFile& operator=(const LogFile&) = delete;

	bool Open(const std::string& path);
	void Close();

	void Write(const char* text);
	void Queue(const char* text);
	void Flush();

	bool IsOpen() const { return m_open; }
	bool IsFull() const { return m_full; }
	unsigned Dropped() const { return m_dropped; }
	std::string Path() const;

private:
	struct Record
	{
		SYSTEMTIME time;
		char text[kQueuedLineBytes];
	};

	void TakeQueue();
	void WriteQueue();
	void WriteRepeats();
	void WriteLine(const SYSTEMTIME& time, const char* text);

	const size_t m_limitBytes;
	mutable CRITICAL_SECTION m_fileLock;
	SRWLOCK m_queueLock = SRWLOCK_INIT;
	std::vector<Record> m_queue;
	std::vector<Record> m_batch;
	FILE* m_file = nullptr;
	std::string m_path;
	size_t m_written = 0;
	char m_lastLine[kLineBytes] = {};
	unsigned m_repeats = 0;
	unsigned m_reportedDropped = 0;
	std::atomic<bool> m_open{ false };
	std::atomic<bool> m_full{ false };
	std::atomic<unsigned> m_dropped{ 0 };
};
