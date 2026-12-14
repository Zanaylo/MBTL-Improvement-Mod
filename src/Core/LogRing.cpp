#include "Core/LogRing.h"

#include <algorithm>

LogRing::LogRing(size_t capacity)
	: m_entries((std::max<size_t>)(capacity, 1))
{
}

void LogRing::Push(LogLevel level, uint32_t msOfDay, const char* text)
{
	if (text == nullptr)
		return;

	std::lock_guard<std::mutex> lock(m_lock);
	++m_counts[static_cast<int>(level)];

	if (m_newest != 0)
	{
		LogEntry& last = m_entries[(m_newest - 1) % m_entries.size()];

		if (last.level == level && last.text == text)
		{
			++last.repeats;
			return;
		}
	}

	++m_newest;
	LogEntry& entry = m_entries[(m_newest - 1) % m_entries.size()];
	entry.sequence = m_newest;
	entry.msOfDay = msOfDay;
	entry.repeats = 0;
	entry.level = level;
	entry.text.assign(text);
}

uint32_t LogRing::Newest() const
{
	std::lock_guard<std::mutex> lock(m_lock);
	return m_newest;
}

uint32_t LogRing::Count(LogLevel level) const
{
	std::lock_guard<std::mutex> lock(m_lock);
	return m_counts[static_cast<int>(level)];
}

void LogRing::CopySince(uint32_t after, std::vector<LogEntry>& out) const
{
	std::lock_guard<std::mutex> lock(m_lock);

	const uint32_t capacity = static_cast<uint32_t>(m_entries.size());
	const uint32_t oldest = m_newest > capacity ? m_newest - capacity + 1 : 1;

	out.clear();

	for (uint32_t sequence = (std::max)(after + 1, oldest); sequence <= m_newest; ++sequence)
		out.push_back(m_entries[(sequence - 1) % capacity]);
}
