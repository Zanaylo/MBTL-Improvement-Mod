#pragma once

namespace StageResolution
{
	constexpr int kCount = 7;
	constexpr int kGame = 3;
	constexpr unsigned kGameWidth = 1280;
	constexpr unsigned kGameHeight = 720;

	struct Size
	{
		unsigned width;
		unsigned height;
	};

	int Clamp(int level);
	const char* Name(int level);
	Size SizeOf(int level);
	bool Replaces(int level, bool potato);
}
