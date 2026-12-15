#pragma once

#include <cstdint>
#include <vector>

class ReplaySnapshot
{
public:
	void Take(int frame);
	bool Load();

	int Frame() const { return m_frame; }
	int Streams() const { return m_streams; }

private:
	static constexpr int kMaxStreams = 4;
	static constexpr int kCursorFields = 4;

	struct Cursor
	{
		uint32_t fields[kCursorFields] = {};
	};

	std::vector<uint8_t> m_state;
	Cursor m_cursors[kMaxStreams];
	int m_streams = 0;
	int m_frame = 0;
	uint32_t m_round = 0;
};
