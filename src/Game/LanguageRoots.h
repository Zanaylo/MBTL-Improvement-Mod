#pragma once

namespace LanguageRoots
{
	constexpr int kSlots = 4;

	bool Initialize();
	const char* At(int slot);
}
