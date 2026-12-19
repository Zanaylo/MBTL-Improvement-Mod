#include "Palette/PaletteChoice.h"

#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Palette/Characters.h"
#include "Palette/EffectPaint.h"
#include "Palette/ExtendedLooks.h"
#include "Palette/PaletteControl.h"
#include "Palette/PaletteFile.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PaletteOwner.h"
#include "Palette/PalettePair.h"
#include "Palette/PalettePaint.h"
#include "Palette/PaletteTwins.h"

#include <windows.h>

#include <cstring>
#include <memory>

namespace {

constexpr const char* kSection = "PaletteChoice";
constexpr size_t kFileLength = 128;
constexpr int kNotAMember = -1;

char g_remembered[kFileLength] = {};

struct Seat
{
	int chara = -1;
	bool tried = false;
	bool dressedHere = false;
	LookMemory::Slot slot = LookMemory::Slot::Count;
	unsigned confirms = 0;
	int picked = -1;
	unsigned generation = 0;
	char worn[kFileLength] = {};
};

Seat g_seats[PaletteChoice::kSeats] = {};

bool Valid(int seat)
{
	return seat >= 0 && seat < PaletteChoice::kSeats;
}

int WornIndex(int seat, int chara)
{
	const char* const worn = PaletteChoice::WornFile(seat);

	if (worn[0] == '\0')
		return -1;

	for (int i = 0; i < PaletteLibrary::GetCount(chara); ++i)
	{
		if (strcmp(PaletteLibrary::GetName(chara, i), worn) == 0)
			return i;
	}

	return -1;
}

void Strip(int seat)
{
	PalettePaint::Clear(seat);
	EffectPaint::Clear(seat);
	PaletteChoice::NoteBare(seat);

	++g_seats[seat].generation;
}

bool FollowMain(int partnerSeat)
{
	const int partner = PaletteOwner::CharaNumber(partnerSeat);

	if (PalettePair::IsCompanion(partner, PaletteChoice::WornFile(partnerSeat)))
		Strip(partnerSeat);

	if (PaletteChoice::Remembered(partner)[0] != '\0')
		return false;

	const int mainSeat = PaletteOwner::SeatOf(PaletteOwner::SideOf(partnerSeat), 0);
	const char* const worn = PaletteChoice::WornFile(mainSeat);

	if (!PalettePair::HasCompanion(PaletteOwner::CharaNumber(mainSeat), worn))
		return false;

	if (!PaletteChoice::Apply(partnerSeat, partner, PaletteFile::CompanionOf(worn).c_str()))
		return false;

	++g_seats[partnerSeat].generation;
	return true;
}

void DressFromMain(int seat)
{
	if (FollowMain(seat))
		g_seats[seat].dressedHere = true;
}

bool DressTwin(int seat)
{
	const int twinSeat = PaletteOwner::TwinSeat(seat);

	if (!g_settings.paletteMatchMaids || twinSeat < 0 || !PaletteControl::CanEdit(twinSeat))
		return false;

	const int twin = PaletteOwner::CharaNumber(twinSeat);
	const std::string file = PaletteTwins::Of(PaletteOwner::CharaNumber(seat), PaletteChoice::WornFile(seat));

	if (file.empty())
		return false;

	if (_stricmp(PaletteChoice::WornFile(twinSeat), file.c_str()) == 0)
		return true;

	if (!PaletteChoice::Apply(twinSeat, twin, file.c_str()))
	{
		LOG("palettes: %s's matching '%s' could not be read", Characters::Name(twin), file.c_str());
		return false;
	}

	++g_seats[twinSeat].generation;
	return true;
}

void MatchTwins(int seat)
{
	const int first = PaletteOwner::SeatOf(PaletteOwner::SideOf(seat), 0);
	const int second = PaletteOwner::TwinSeat(first);

	if (second < 0 || !g_seats[first].tried || !g_seats[second].tried)
		return;

	if (DressTwin(first))
	{
		g_seats[second].dressedHere = true;
		return;
	}

	if (PaletteChoice::WornFile(first)[0] == '\0' && DressTwin(second))
		g_seats[first].dressedHere = true;
}

void Dress(int seat, int chara)
{
	char file[kFileLength] = {};
	strncpy_s(file, PaletteChoice::Remembered(chara), _TRUNCATE);

	if (file[0] == '\0')
	{
		if (PaletteOwner::MemberOf(seat) > 0)
			DressFromMain(seat);

		return;
	}

	if (!PaletteChoice::Apply(seat, chara, file))
	{
		LOG("palettes: %s's remembered '%s' could not be read", Characters::Name(chara), file);
		PaletteChoice::Forget(chara);
		return;
	}

	++g_seats[seat].generation;
	g_seats[seat].dressedHere = true;
	LOG("palettes: %s on p%d is wearing '%s' again", Characters::Name(chara), PaletteOwner::SideOf(seat) + 1, file);

	const int partnerSeat = PaletteOwner::PartnerSeat(seat);

	if (partnerSeat >= 0 && g_seats[partnerSeat].tried)
		DressFromMain(partnerSeat);
}

int MemberIndex(int picked, int chara)
{
	for (int member = 0; member < CharaLook::kMembers; ++member)
	{
		if (Characters::MemberOf(picked, member) == chara)
			return member;
	}

	return kNotAMember;
}

bool DressFromPick(int seat, int chara)
{
	const int picked = g_seats[seat].picked;
	const int member = MemberIndex(picked, chara);
	const LookMemory::Slot slot = g_seats[seat].slot;
	CharaLook::Look look;

	if (!g_settings.paletteExtendedSlots || member == kNotAMember || !LookMemory::Recall(slot, picked, look))
		return false;

	const std::string& file = look.files[member];

	if (PalettePaint::IsStaged(seat) && _stricmp(file.c_str(), PaletteChoice::WornFile(seat)) == 0)
		return true;

	if (PalettePaint::IsStaged(seat))
		Strip(seat);

	if (file.empty())
		return true;

	if (!PaletteChoice::Apply(seat, chara, file.c_str()))
	{
		LOG("palettes: '%s', picked for %s, could not be read", file.c_str(), Characters::Name(chara));
		LookMemory::Forget(slot, picked);
		return false;
	}

	++g_seats[seat].generation;
	g_seats[seat].dressedHere = true;
	LOG("palettes: %s on p%d is wearing '%s', the last pick", Characters::Name(chara),
		PaletteOwner::SideOf(seat) + 1, file.c_str());
	return true;
}

void StartFromThePick(int seat)
{
	Seat& entry = g_seats[seat];
	const LookMemory::Slot slot = LookMemory::SlotOf(PaletteOwner::SideOf(seat), PaletteControl::IsOnline());
	const unsigned confirms = LookMemory::Confirms(slot);
	const int picked = PaletteOwner::PickedChara(PaletteOwner::SideOf(seat));

	if (entry.slot == slot && entry.confirms == confirms && entry.picked == picked)
		return;

	entry.slot = slot;
	entry.confirms = confirms;
	entry.picked = picked;
	entry.tried = false;
}

void Undress(int seat, int chara)
{
	Seat& entry = g_seats[seat];

	entry.chara = chara;
	entry.tried = false;
	entry.dressedHere = false;

	Strip(seat);
}

void Follow(int seat)
{
	Seat& entry = g_seats[seat];
	const int chara = PaletteOwner::CharaNumber(seat);

	if (chara < 0)
	{
		entry.tried = false;
		return;
	}

	if (chara != entry.chara)
		Undress(seat, chara);

	StartFromThePick(seat);

	const bool mine = PaletteControl::CanEdit(seat);

	if (entry.dressedHere && !mine)
	{
		LOG("palettes: p%d turned out not to be ours, so what this machine put on came off",
			PaletteOwner::SideOf(seat) + 1);
		Undress(seat, chara);
		return;
	}

	if (entry.tried || !mine)
		return;

	entry.tried = true;

	if (DressFromPick(seat, chara) || PalettePaint::IsStaged(seat))
		return;

	Dress(seat, chara);
	MatchTwins(seat);
}

}

const char* PaletteChoice::Remembered(int chara)
{
	g_remembered[0] = '\0';

	if (chara < 0)
		return g_remembered;

	Ini::GetString(kSection, Characters::Name(chara), "", g_remembered, sizeof(g_remembered),
		Settings::IniPath().c_str());

	return g_remembered;
}

void PaletteChoice::Remember(int chara, const char* file)
{
	if (chara < 0 || file == nullptr || file[0] == '\0' || PalettePair::IsCompanion(chara, file))
		return;

	Settings::SaveString(kSection, Characters::Name(chara), file);
}

void PaletteChoice::Forget(int chara)
{
	if (chara >= 0)
		Settings::SaveString(kSection, Characters::Name(chara), "");
}

bool PaletteChoice::Apply(int seat, int chara, const char* file)
{
	if (!Valid(seat) || chara < 0 || file == nullptr || file[0] == '\0')
		return false;

	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (!PaletteFile::Load(PaletteLibrary::PathOf(chara, file), *content))
		return false;

	PalettePaint::Clear(seat);

	for (int sub = 0; sub < PaletteFile::kSubPalettes; ++sub)
	{
		if ((content->subMask & (1u << sub)) != 0)
			PalettePaint::Stage(seat, sub, content->pages[sub]);
	}

	EffectPaint::SetBlock(seat, content->hasEffects ? content->effects : nullptr);

	NoteWorn(seat, file);
	return true;
}

bool PaletteChoice::Wear(int seat, const char* file)
{
	if (!Valid(seat))
		return false;

	const int chara = PaletteOwner::CharaNumber(seat);

	if (!Apply(seat, chara, file))
		return false;

	Remember(chara, file);

	g_seats[seat].chara = chara;
	g_seats[seat].tried = true;
	++g_seats[seat].generation;

	DressPartner(seat);
	return true;
}

void PaletteChoice::Bare(int seat)
{
	if (!Valid(seat))
		return;

	Forget(PaletteOwner::CharaNumber(seat));
	Strip(seat);

	g_seats[seat].tried = true;
	DressPartner(seat);
}

void PaletteChoice::DressPartner(int seat)
{
	if (DressTwin(seat))
	{
		const int twinSeat = PaletteOwner::TwinSeat(seat);
		Remember(PaletteOwner::CharaNumber(twinSeat), WornFile(twinSeat));
	}

	const int partnerSeat = PaletteOwner::PartnerSeat(seat);

	if (partnerSeat >= 0)
	{
		if (PalettePair::HasCompanion(PaletteOwner::CharaNumber(seat), WornFile(seat)))
			Forget(PaletteOwner::CharaNumber(partnerSeat));

		FollowMain(partnerSeat);
	}

	KeepLook(seat);
}

CharaLook::Look PaletteChoice::LastLook(LookMemory::Slot slot, int picked)
{
	CharaLook::Look look;

	if (LookMemory::Recall(slot, picked, look))
		return look;

	for (int member = 0; member < CharaLook::kMembers; ++member)
		look.files[member] = Remembered(Characters::MemberOf(picked, member));

	ExtendedLooks::Complete(picked, look);
	return look;
}

void PaletteChoice::KeepLook(int seat)
{
	const int side = PaletteOwner::SideOf(seat);
	const int picked = PaletteOwner::PickedChara(side);

	if (picked < 0)
		return;

	CharaLook::Look look;

	for (int member = 0; member < PaletteOwner::kMembers; ++member)
	{
		const int memberSeat = PaletteOwner::SeatOf(side, member);
		const int index = MemberIndex(picked, PaletteOwner::CharaNumber(memberSeat));

		if (index != kNotAMember)
			look.files[index] = WornFile(memberSeat);
	}

	LookMemory::Remember(LookMemory::SlotOf(side, PaletteControl::IsOnline()), picked, look);
}

void PaletteChoice::RefreshPartner(int chara, const char* file)
{
	for (int side = 0; side < PaletteOwner::kSides; ++side)
	{
		const int seat = PaletteOwner::SeatOf(side, 0);

		if (PaletteOwner::CharaNumber(seat) == chara && _stricmp(WornFile(seat), file) == 0 &&
			PaletteControl::CanEdit(seat))
		{
			DressPartner(seat);
		}
	}
}

void PaletteChoice::RefreshTwin(int chara, const char* file)
{
	for (int seat = 0; seat < kSeats; ++seat)
	{
		if (PaletteOwner::CharaNumber(seat) == chara && _stricmp(WornFile(seat), file) == 0 &&
			PaletteControl::CanEdit(seat))
		{
			DressPartner(seat);
		}
	}
}

bool PaletteChoice::Step(int seat, int steps)
{
	if (!Valid(seat) || steps == 0 || !PaletteControl::CanEdit(seat))
		return false;

	const int chara = PaletteOwner::CharaNumber(seat);
	const int count = chara >= 0 ? PaletteLibrary::GetCount(chara) : 0;

	if (count <= 0)
		return false;

	const int slots = count + 1;
	int target = (WornIndex(seat, chara) + 1 + steps) % slots;

	if (target < 0)
		target += slots;

	if (target > 0)
		return Wear(seat, PaletteLibrary::GetName(chara, target - 1));

	Bare(seat);
	return true;
}

int PaletteChoice::LocalPlayer()
{
	const int local = PaletteControl::LocalPlayer();
	return local >= 0 ? local : 0;
}

const char* PaletteChoice::WornFile(int seat)
{
	return Valid(seat) ? g_seats[seat].worn : "";
}

void PaletteChoice::NoteWorn(int seat, const char* file)
{
	if (Valid(seat))
		strncpy_s(g_seats[seat].worn, file != nullptr ? file : "", _TRUNCATE);
}

void PaletteChoice::NoteBare(int seat)
{
	if (Valid(seat))
		g_seats[seat].worn[0] = '\0';
}

unsigned PaletteChoice::GetGeneration(int seat)
{
	return Valid(seat) ? g_seats[seat].generation : 0;
}

void PaletteChoice::OnFrame()
{
	for (int seat = 0; seat < kSeats; ++seat)
		Follow(seat);
}
