#pragma once

class ChoicePicker
{
public:
	static constexpr int kVisibleRows = 10;

	bool Open(int itemId, int count, int current);
	void Close();
	void Step(int delta);
	void Page(int delta);

	bool IsOpen() const;
	int ItemId() const;
	int Count() const;
	int Selected() const;
	int First() const;
	int Rows() const;

private:
	void Select(int index);

	int m_itemId = 0;
	int m_count = 0;
	int m_selected = 0;
	int m_first = 0;
};
