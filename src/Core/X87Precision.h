#pragma once

#include <cstdint>

class FullX87Precision
{
public:
	FullX87Precision()
	{
		uint16_t control = 0;
		__asm fnstcw control
		m_previous = control;

		if ((control & kPrecisionMask) == kPrecisionMask)
			return;

		control |= kPrecisionMask;
		__asm fldcw control
		m_raised = true;
	}

	~FullX87Precision()
	{
		if (!m_raised)
			return;

		uint16_t control = m_previous;
		__asm fldcw control
	}

	FullX87Precision(const FullX87Precision&) = delete;
	FullX87Precision& operator=(const FullX87Precision&) = delete;

private:
	static constexpr uint16_t kPrecisionMask = 0x0300;

	uint16_t m_previous = 0;
	bool m_raised = false;
};
