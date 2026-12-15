#pragma once

namespace Characters
{
	constexpr int kCount = 23;

	const char* Name(int chara);
	bool OwnsPalettes(int chara);

	int PartnerOf(int chara);
	int MainOf(int chara);
	bool InLibrary(int chara);
}
