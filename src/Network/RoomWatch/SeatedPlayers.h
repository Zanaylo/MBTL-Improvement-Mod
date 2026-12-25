#pragma once

#include <array>
#include <cstdint>

class SeatedPlayers
{
public:
	using Ids = std::array<uint64_t, 2>;

	void Set(const Ids& ids);
	void Clear();
	void KeepShown(uintptr_t playerInfo) const;

private:
	Ids m_ids = {};
};
