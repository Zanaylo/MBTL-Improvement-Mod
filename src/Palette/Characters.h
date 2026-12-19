#pragma once

namespace Characters
{
	constexpr int kCount = 23;

	const char* Name(int chara);
	bool OwnsPalettes(int chara);

	int PartnerOf(int chara);
	int MainOf(int chara);
	int TwinOf(int chara);
	int MemberOf(int picked, int member);
	bool InLibrary(int chara);
}
