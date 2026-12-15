#pragma once

#include <cstdint>

namespace Players
{
	constexpr int kTeams = 2;

	uintptr_t Chara(int team);
	bool TakeFromAi(int team);
}
