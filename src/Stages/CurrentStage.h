#pragma once

#include <cstdint>

namespace CurrentStage
{
	inline constexpr int kNone = -1;

	void Install();
	bool IsAvailable();

	bool Read(int32_t& out);
	int InBattle();
}
