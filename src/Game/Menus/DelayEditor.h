#pragma once

class DelayEditor
{
public:
	void Open(int itemId, int frames, int most);
	void Close();
	void Step(int horizontal, int vertical);
	void Revert();

	bool IsOpen() const { return m_open; }
	int ItemId() const { return m_itemId; }
	int Frames() const { return m_frames; }

private:
	bool m_open = false;
	int m_itemId = 0;
	int m_frames = 0;
	int m_before = 0;
	int m_most = 0;
};
