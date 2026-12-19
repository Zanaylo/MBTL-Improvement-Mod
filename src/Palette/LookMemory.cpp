#include "Palette/LookMemory.h"

#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Palette/Characters.h"

#include <Windows.h>

namespace {

constexpr const char* kSection = "CharacterSelectPalettes";
constexpr int kSlots = static_cast<int>(LookMemory::Slot::Count);
constexpr const char* kPrefixes[kSlots] = { "P1.", "P2.", "Online." };
constexpr DWORD kTextLength = 600;

struct Entry
{
	bool loaded = false;
	bool known = false;
	CharaLook::Look look;
};

Entry g_entries[kSlots][Characters::kCount];
unsigned g_confirms[kSlots] = {};

bool Valid(int picked)
{
	return picked >= 0 && picked < Characters::kCount;
}

std::string KeyOf(LookMemory::Slot slot, int picked)
{
	return std::string(kPrefixes[static_cast<int>(slot)]) + Characters::Name(picked);
}

Entry& EntryOf(LookMemory::Slot slot, int picked)
{
	Entry& entry = g_entries[static_cast<int>(slot)][picked];

	if (entry.loaded)
		return entry;

	char text[kTextLength] = {};
	Ini::GetString(kSection, KeyOf(slot, picked).c_str(), "", text, kTextLength, Settings::IniPath().c_str());

	entry.loaded = true;
	entry.known = CharaLook::FromText(text, entry.look);
	return entry;
}

}

LookMemory::Slot LookMemory::SlotOf(int side, bool online)
{
	if (online)
		return Slot::Online;

	return side == 0 ? Slot::Player1 : Slot::Player2;
}

bool LookMemory::Recall(Slot slot, int picked, CharaLook::Look& out)
{
	if (!Valid(picked))
		return false;

	const Entry& entry = EntryOf(slot, picked);

	if (entry.known)
		out = entry.look;

	return entry.known;
}

void LookMemory::Remember(Slot slot, int picked, const CharaLook::Look& look)
{
	if (!Valid(picked))
		return;

	Entry& entry = EntryOf(slot, picked);

	if (entry.known && CharaLook::Same(entry.look, look))
		return;

	entry.known = true;
	entry.look = look;
	Settings::SaveString(kSection, KeyOf(slot, picked).c_str(), CharaLook::ToText(look).c_str());
}

void LookMemory::Forget(Slot slot, int picked)
{
	if (!Valid(picked) || !EntryOf(slot, picked).known)
		return;

	EntryOf(slot, picked).known = false;
	Settings::SaveString(kSection, KeyOf(slot, picked).c_str(), "");
}

void LookMemory::Confirm(Slot slot, int picked, const CharaLook::Look& look)
{
	Remember(slot, picked, look);
	++g_confirms[static_cast<int>(slot)];
}

unsigned LookMemory::Confirms(Slot slot)
{
	return g_confirms[static_cast<int>(slot)];
}

void LookMemory::Reload()
{
	for (auto& slot : g_entries)
	{
		for (Entry& entry : slot)
			entry = Entry();
	}
}
