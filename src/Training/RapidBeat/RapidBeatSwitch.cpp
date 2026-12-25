#include "Training/RapidBeat/RapidBeatSwitch.h"

#include "Game/GameField.h"
#include "Game/GameOffsets.h"

namespace {

namespace Off = GameOffsets::RapidBeat;

bool IsType(int type)
{
	return type >= 0 && type < RapidBeatSwitch::kTypes;
}

void ClearProgress(uintptr_t list)
{
	for (int word = 0; word < Off::kListProgressWords; ++word)
		GameField::At(list, Off::kListProgress + word * sizeof(uint32_t)) = 0;

	const uintptr_t end = GameField::At(list, Off::kListEntries + sizeof(uint32_t));
	for (uintptr_t entry = GameField::At(list, Off::kListEntries); entry + Off::kEntryStride <= end; entry += Off::kEntryStride)
		GameField::At(entry, Off::kEntryProgress) = 0;
}

}

RapidBeatSwitch::RapidBeatSwitch(ICommandListLoader& loader)
	: m_loader(loader)
{
}

void RapidBeatSwitch::Observe(uintptr_t chara)
{
	if (chara == 0)
		return;

	const uint32_t list = GameField::At(chara, Off::kCommandList);
	const int type = static_cast<int>(GameField::At(chara, Off::kType));
	if (list == 0 || !IsType(type))
		return;

	const auto found = m_known.find(chara);
	if (found != m_known.end() && found->second.lists[found->second.live] == list)
		return;

	Known fresh;
	fresh.live = type;
	fresh.lists[type] = list;
	m_known[chara] = fresh;
}

bool RapidBeatSwitch::Use(uintptr_t chara, int type)
{
	if (chara == 0 || !IsType(type) || GameField::At(chara, Off::kCommandList) == 0)
		return false;

	Observe(chara);

	const auto found = m_known.find(chara);
	if (found == m_known.end())
		return false;

	if (found->second.live == type)
		return true;

	if (!Install(chara, found->second, type))
		return false;

	ClearProgress(GameField::At(chara, Off::kCommandList));
	return true;
}

bool RapidBeatSwitch::FollowType(uintptr_t chara)
{
	const auto found = m_known.find(chara);
	if (found == m_known.end())
		return false;

	Known& known = found->second;
	const int type = static_cast<int>(GameField::At(chara, Off::kType));
	if (type == known.live)
		return true;

	if (IsType(type))
		return Install(chara, known, type);

	GameField::At(chara, Off::kType) = known.live;
	return false;
}

void RapidBeatSwitch::Forget()
{
	m_known.clear();
}

bool RapidBeatSwitch::Install(uintptr_t chara, Known& known, int type)
{
	GameField::At(chara, Off::kType) = type;

	if (known.lists[type] == 0)
	{
		if (!m_loader.Load(chara))
		{
			GameField::At(chara, Off::kType) = known.live;
			GameField::At(chara, Off::kCommandList) = known.lists[known.live];
			return false;
		}

		known.lists[type] = GameField::At(chara, Off::kCommandList);
	}

	GameField::At(chara, Off::kCommandList) = known.lists[type];
	known.live = type;
	return true;
}
