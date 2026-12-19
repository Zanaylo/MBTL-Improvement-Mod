#include "Palette/Characters.h"

#include <cstdio>

namespace {

// Picking the duo loads Hisui (1) and Kohaku (4), each with their own palette.
constexpr int kHisui = 1;
constexpr int kKohaku = 4;
constexpr int kHisuiAndKohaku = 7;
constexpr int kMario = 17;
constexpr int kSister = 18;
constexpr int kNobody = -1;

constexpr const char* kNames[Characters::kCount] = {
	"Arcueid",
	"Hisui",
	"Akiha",
	"Shiki",
	"Kohaku",
	"Roa",
	"Kouma",
	"Hisui & Kohaku",
	"Noel",
	"Vlov",
	"Red Arcueid",
	"Ciel",
	"Saber",
	"Miyako",
	"Dead Apostle Noel",
	"Aoko",
	"Powered Ciel",
	"Mario",
	"Sister",
	"Neco-Arc",
	"Mash",
	"Ushiwakamaru",
	"Edmond Dantes",
};

}

const char* Characters::Name(int chara)
{
	static char fallback[16] = {};

	if (chara >= 0 && chara < kCount && kNames[chara] != nullptr)
		return kNames[chara];

	sprintf_s(fallback, "chr%03d", chara);
	return fallback;
}

bool Characters::OwnsPalettes(int chara)
{
	return chara >= 0 && chara < kCount && chara != kHisuiAndKohaku;
}

int Characters::PartnerOf(int chara)
{
	return chara == kMario ? kSister : kNobody;
}

int Characters::MainOf(int chara)
{
	return chara == kSister ? kMario : kNobody;
}

int Characters::TwinOf(int chara)
{
	if (chara == kHisui)
		return kKohaku;

	return chara == kKohaku ? kHisui : kNobody;
}

int Characters::MemberOf(int picked, int member)
{
	if (picked == kHisuiAndKohaku)
		return member == 0 ? kHisui : kKohaku;

	if (!OwnsPalettes(picked))
		return kNobody;

	return member == 0 ? picked : PartnerOf(picked);
}

bool Characters::InLibrary(int chara)
{
	return OwnsPalettes(chara) && MainOf(chara) == kNobody;
}
