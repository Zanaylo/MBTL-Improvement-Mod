#pragma once

#include <cstdint>

class LeverRelease
{
public:
	static constexpr int kLeastFrames = 9;

	void Arm(int direction);
	bool IsArmed() const;

	int Filter(int lever, int held, uint32_t frame);

private:
	int m_direction = 0;
	int m_frames = 0;
	uint32_t m_lastFrame = 0;
};
