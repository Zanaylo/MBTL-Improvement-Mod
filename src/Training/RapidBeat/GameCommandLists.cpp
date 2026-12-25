#include "Training/RapidBeat/GameCommandLists.h"

#include "Core/logger.h"
#include "Game/GameField.h"
#include "Game/GameOffsets.h"
#include "Game/GameString.h"
#include "Training/RapidBeat/CommandListFile.h"

#include <string>

namespace {

namespace Off = GameOffsets::RapidBeat;
namespace Chara = GameOffsets::Meter::Chara;

class CurrentChara
{
public:
	CurrentChara(uintptr_t* currentEnd, uintptr_t chara)
		: m_end(currentEnd)
	{
		uintptr_t* const entry = reinterpret_cast<uintptr_t*>(*m_end);
		const uintptr_t capacity = m_end[1];
		if (entry == nullptr || *m_end + Off::kCurrentStride > capacity)
			return;

		entry[0] = chara;
		entry[1] = 0;
		*m_end += Off::kCurrentStride;
		m_pushed = true;
	}

	~CurrentChara()
	{
		if (m_pushed)
			*m_end -= Off::kCurrentStride;
	}

	CurrentChara(const CurrentChara&) = delete;
	CurrentChara& operator=(const CurrentChara&) = delete;

	bool IsPushed() const { return m_pushed; }

private:
	uintptr_t* m_end;
	bool m_pushed = false;
};

// GetRapidBeatType answers "On" for a CPU character, whatever type it has.
class HumanControl
{
public:
	explicit HumanControl(uintptr_t chara)
		: m_flag(*reinterpret_cast<uint8_t*>(chara + Chara::kAiControlled)), m_before(m_flag)
	{
		m_flag = 0;
	}

	~HumanControl() { m_flag = m_before; }

	HumanControl(const HumanControl&) = delete;
	HumanControl& operator=(const HumanControl&) = delete;

private:
	uint8_t& m_flag;
	uint8_t m_before;
};

// The game's compiler left this one with the stack argument cleaned by the caller, unlike __fastcall.
void CallLoadCommands(const uint8_t* function, uintptr_t chara, const char* path, const char* name)
{
	const uintptr_t load = reinterpret_cast<uintptr_t>(function);

	__asm
	{
		push name
		mov ecx, chara
		mov edx, path
		mov eax, load
		call eax
		add esp, 4
	}
}

}

GameCommandLists::GameCommandLists(const RapidBeatAddresses& map)
	: m_map(map)
{
}

bool GameCommandLists::Load(uintptr_t chara)
{
	std::string path;
	std::string name;
	const uintptr_t before = GameField::At(chara, Off::kCommandList);
	if (!CommandListFile::FromTable(GameString::Text(before + Off::kListTable), path, name))
		return false;

	const CurrentChara current(m_map.currentEnd, chara);
	if (!current.IsPushed())
		return false;

	const HumanControl control(chara);
	CallLoadCommands(m_map.loadCommands, chara, path.c_str(), name.c_str());

	const uintptr_t built = GameField::At(chara, Off::kCommandList);
	const bool ready = built != 0 && built != before && GameField::At(built, Off::kListReady) != 0 &&
		GameField::At(built, Off::kListEntries) != GameField::At(built, Off::kListEntries + sizeof(uint32_t));

	LOG("RapidBeat: %s, type %u: %s, %u commands", path.c_str(), GameField::At(chara, Off::kType), ready ? "built" : "failed",
		ready ? (GameField::At(built, Off::kListEntries + sizeof(uint32_t)) - GameField::At(built, Off::kListEntries)) / Off::kEntryStride : 0);
	return ready;
}
