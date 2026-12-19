#pragma once

#include <cstdint>
#include <string>

namespace PaletteLibrary
{
	std::string FolderFor(int chara);
	std::string PathOf(int chara, const char* file);

	void Rescan(int chara);
	void Forget();

	int GetCount(int chara);
	const char* GetName(int chara, int index);
	uint64_t GetCreated(int chara, int index);
}
