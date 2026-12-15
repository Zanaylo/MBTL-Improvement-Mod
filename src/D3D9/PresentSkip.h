#pragma once

#include <cstdint>

class PresentSkip
{
public:
	static constexpr int kMostSkips = 3;
	static constexpr uint32_t kMostSkippedMs = 50;

	using Source = bool (*)();

	void SetSource(Source source);
	bool Take(uint32_t now);
	void Presented(uint32_t now);

private:
	Source m_source = nullptr;
	int m_skipped = 0;
	uint32_t m_presentedAt = 0;
	bool m_presentedOnce = false;
};
