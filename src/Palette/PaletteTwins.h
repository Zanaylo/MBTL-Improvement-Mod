#pragma once

#include <string>

namespace PaletteTwins
{
	std::string Of(int chara, const std::string& file);
	std::string PathOf(int chara, const std::string& file);

	bool Link(int chara, const std::string& file, const std::string& twinFile);
	void LinkIfFree(int chara, const std::string& file, const std::string& twinFile);
	void Forget(int chara, const std::string& file);

	void Reload();
}
