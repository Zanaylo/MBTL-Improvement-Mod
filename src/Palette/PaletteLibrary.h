#pragma once

#include <string>

namespace PaletteLibrary
{
	constexpr int kMaxFiles = 64;

	std::string FolderFor(int chara);
	std::string PathOf(int chara, const char* file);

	void Rescan(int chara);
	void Forget();

	int GetCount(int chara);
	const char* GetName(int chara, int index);
}
