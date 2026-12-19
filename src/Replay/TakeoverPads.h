#pragma once

#include <cstdint>

namespace TakeoverPads
{
	constexpr int kNone = -1;

	int Slot(int player);
	int Pressed();
	int Choose();
	bool ResetButtonPressed(int pad);
	bool ResetKeyDown(int pad);

	class Route
	{
	public:
		Route(int side, int pad);
		~Route();

		Route(const Route&) = delete;
		Route& operator=(const Route&) = delete;

	private:
		int32_t m_saved[2] = {};
	};
}
