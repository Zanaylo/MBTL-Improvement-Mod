#include "Game/Menus/ChoicePicker.h"

#include <algorithm>

bool ChoicePicker::Open(int itemId, int count, int current)
{
	if (count < 2 || current < 0 || current >= count)
		return false;

	m_itemId = itemId;
	m_count = count;
	m_first = 0;
	Select(current);
	return true;
}

void ChoicePicker::Close()
{
	m_count = 0;
}

void ChoicePicker::Step(int delta)
{
	if (IsOpen())
		Select((m_selected + delta % m_count + m_count) % m_count);
}

void ChoicePicker::Page(int delta)
{
	if (IsOpen())
		Select((std::min)((std::max)(m_selected + delta * kVisibleRows, 0), m_count - 1));
}

bool ChoicePicker::IsOpen() const
{
	return m_count > 0;
}

int ChoicePicker::ItemId() const
{
	return m_itemId;
}

int ChoicePicker::Count() const
{
	return m_count;
}

int ChoicePicker::Selected() const
{
	return m_selected;
}

int ChoicePicker::First() const
{
	return m_first;
}

int ChoicePicker::Rows() const
{
	return (std::min)(m_count, kVisibleRows);
}

void ChoicePicker::Select(int index)
{
	m_selected = index;
	m_first = (std::min)(m_first, index);
	m_first = (std::max)(m_first, index - kVisibleRows + 1);
}
