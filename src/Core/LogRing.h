#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

enum class LogLevel : uint8_t
{
	Info,
	Warn,
	Error,
	Count
};

struct LogEntry
{
	uint32_t sequence = 0;
	uint32_t msOfDay = 0;
	uint32_t repeats = 0;
	LogLevel level = LogLevel::Info;
	std::string text;
};

class LogRing
{
public:
	explicit LogRing(size_t capacity);

	void Push(LogLevel level, uint32_t msOfDay, const char* text);
	uint32_t Newest() const;
	uint32_t Count(LogLevel level) const;
	void CopySince(uint32_t after, std::vector<LogEntry>& out) const;

private:
	mutable std::mutex m_lock;
	std::vector<LogEntry> m_entries;
	uint32_t m_newest = 0;
	uint32_t m_counts[static_cast<int>(LogLevel::Count)] = {};
};
