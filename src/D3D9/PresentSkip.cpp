#include "D3D9/PresentSkip.h"

void PresentSkip::SetSource(Source source)
{
	m_source = source;
	m_skipped = 0;
}

bool PresentSkip::Take(uint32_t now)
{
	if (m_source == nullptr || !m_source())
	{
		m_skipped = 0;
		return false;
	}

	if (!m_presentedOnce || m_skipped >= kMostSkips || now - m_presentedAt >= kMostSkippedMs)
	{
		m_skipped = 0;
		return false;
	}

	++m_skipped;
	return true;
}

void PresentSkip::Presented(uint32_t now)
{
	m_presentedAt = now;
	m_presentedOnce = true;
}
