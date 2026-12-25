#include "Game/Menus/DelayEditor.h"

#include <algorithm>

namespace {

constexpr int kBigStep = 10;

}

void DelayEditor::Open(int itemId, int frames, int most)
{
	m_open = true;
	m_itemId = itemId;
	m_frames = frames;
	m_before = frames;
	m_most = most;
}

void DelayEditor::Close()
{
	m_open = false;
}

void DelayEditor::Step(int horizontal, int vertical)
{
	m_frames = std::clamp(m_frames + horizontal - vertical * kBigStep, 0, m_most);
}

void DelayEditor::Revert()
{
	m_frames = m_before;
}
