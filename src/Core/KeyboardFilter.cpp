#include "Core/KeyboardFilter.h"

KeyboardFilter::KeyboardFilter(uint8_t releasedFlag)
	: m_releasedFlag(releasedFlag)
{
}

void KeyboardFilter::Apply(uint8_t* state, const uint8_t* previous, bool captured)
{
	for (size_t key = 0; key < kKeys; ++key)
	{
		if ((state[key] & kDown) == 0)
		{
			m_blocked[key] = false;
			continue;
		}

		m_blocked[key] = m_blocked[key] || captured;

		if (!m_blocked[key])
			continue;

		const bool gameSawItDown = previous != nullptr && (previous[key] & kDown) != 0;
		state[key] = gameSawItDown ? m_releasedFlag : 0;
	}
}
