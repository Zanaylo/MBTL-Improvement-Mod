#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace OstSources
{
	enum Game
	{
		Game_None,
		Game_UNI2,
		Game_UNI,
		Game_MBAA,
		Game_DFCI,
	};

	struct Track
	{
		std::string file;
		std::string title;
		std::string loop;
		std::string loopPos;
		int sourceSlot;
		std::vector<uint8_t> audio;
	};

	struct Scene
	{
		int slot;
		std::string file;
	};

	struct Album
	{
		const char* tag;
		const char* prefix;
		const char* name;
		std::vector<Track> tracks;
		std::vector<Scene> scenes;
	};

	Game Detect(const char* folder);
	const char* Name(Game game);

	bool Read(Game game, const std::string& folder, Album& out, std::string& outError);
	std::vector<Track> ParseTable(const std::vector<uint8_t>& table);
}
