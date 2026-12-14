#pragma once

#include <cstdint>

namespace PlayerHealth
{
	struct Health
	{
		int current;
		int trailing;
		int max;
	};

	bool Read(uintptr_t chara, Health& out);
}
