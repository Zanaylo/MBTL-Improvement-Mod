#pragma once

#include <cstddef>
#include <cstdint>

class KeyboardFilter
{
public:
	static constexpr size_t kKeys = 256;
	static constexpr uint8_t kDown = 0x80;

	explicit KeyboardFilter(uint8_t releasedFlag = 0);

	void Apply(uint8_t* state, const uint8_t* previous, bool captured);

private:
	uint8_t m_releasedFlag;
	bool m_blocked[kKeys] = {};
};
