#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ReplayFile
{
	constexpr int kPlayers = 2;
	constexpr int kNobody = -1;
	constexpr size_t kHeaderBytes = 0x226;

	struct Player
	{
		uint64_t steamId = 0;
		int chara = kNobody;
	};

	struct Info
	{
		int version = 0;
		SYSTEMTIME time = {};
		size_t fileBytes = 0;
		bool isProtected = false;
		int winner = kNobody;
		Player players[kPlayers];
	};

	bool ReadHeader(const std::vector<uint8_t>& head, Info& out);
	bool IsWhole(const std::vector<uint8_t>& file);

	bool ToGameRecord(const std::vector<uint8_t>& file, std::vector<uint8_t>& out);
}
