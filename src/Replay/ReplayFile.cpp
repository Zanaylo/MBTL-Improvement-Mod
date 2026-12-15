#include "Replay/ReplayFile.h"

#include <cstring>

namespace {

constexpr size_t kVersionAt = 0x00;
constexpr size_t kAuthorAt = 0x108;
constexpr size_t kFlagsAt = 0x110;
constexpr size_t kTimeAt = 0x112;
constexpr size_t kTimeFields = 8;
constexpr size_t kPayloadSizeAt = 0x122;
constexpr size_t kProtectedAt = 0x126;
constexpr size_t kResultsAt = 0x12A;
constexpr size_t kWinnerAt = 0x12E;
constexpr size_t kPlayersAt = 0x136;
constexpr size_t kPayloadAt = 0x216;
constexpr size_t kTailBytes = kTimeFields * sizeof(uint16_t);
constexpr size_t kMaxPayload = 0x5000;

constexpr size_t kPlayerStride = 0x70;
constexpr size_t kPlayerNumbersAt = 0x08;
constexpr size_t kPlayerCharaAt = 0x10;
constexpr size_t kPlayerTitleAt = 0x20;
constexpr size_t kPlayerTitleBytes = 0x20;
constexpr size_t kPlayerColoursAt = 0x40;

constexpr size_t kRecordBytes = 0x5230;
constexpr size_t kRecordPayloadSizeAt = 0x124;
constexpr size_t kRecordProtectedAt = 0x128;
constexpr size_t kRecordResultsAt = 0x12C;
constexpr size_t kRecordPlayersAt = 0x138;
constexpr size_t kRecordPayloadAt = 0x218;
constexpr size_t kRecordTailAt = 0x5218;

constexpr char kMark[] = "MBTLReplayFile";

template <typename T>
T ReadBig(const uint8_t* at)
{
	T value = 0;

	for (size_t i = 0; i < sizeof(T); ++i)
		value = static_cast<T>((static_cast<uint64_t>(value) << 8) | at[i]);

	return value;
}

template <typename T>
void CopyBig(const uint8_t* from, uint8_t* to, size_t bytes)
{
	for (size_t at = 0; at < bytes; at += sizeof(T))
	{
		const T value = ReadBig<T>(from + at);
		std::memcpy(to + at, &value, sizeof(value));
	}
}

SYSTEMTIME ReadTime(const uint8_t* at)
{
	SYSTEMTIME time = {};
	static_assert(sizeof(time) == kTailBytes, "the file stores a whole SYSTEMTIME");

	CopyBig<uint16_t>(at, reinterpret_cast<uint8_t*>(&time), sizeof(time));
	return time;
}

void CopyPlayer(const uint8_t* from, uint8_t* to)
{
	CopyBig<uint64_t>(from, to, sizeof(uint64_t));
	CopyBig<uint32_t>(from + kPlayerNumbersAt, to + kPlayerNumbersAt, kPlayerTitleAt - kPlayerNumbersAt);
	std::memcpy(to + kPlayerTitleAt, from + kPlayerTitleAt, kPlayerTitleBytes);
	CopyBig<uint32_t>(from + kPlayerColoursAt, to + kPlayerColoursAt, kPlayerStride - kPlayerColoursAt);
}

}

bool ReplayFile::ReadHeader(const std::vector<uint8_t>& head, Info& out)
{
	out = Info();

	if (head.size() < kHeaderBytes || std::memcmp(head.data() + kPayloadAt, kMark, sizeof(kMark)) != 0)
		return false;

	const uint8_t* const file = head.data();
	const int winner = static_cast<int>(ReadBig<uint32_t>(file + kWinnerAt));

	out.version = static_cast<int>(ReadBig<uint32_t>(file + kVersionAt));
	out.time = ReadTime(file + kTimeAt);
	out.fileBytes = kPayloadAt + ReadBig<uint32_t>(file + kPayloadSizeAt) + kTailBytes;
	out.isProtected = ReadBig<uint32_t>(file + kProtectedAt) == 1;
	out.winner = winner >= 0 && winner < kPlayers ? winner : kNobody;

	for (int side = 0; side < kPlayers; ++side)
	{
		const uint8_t* const player = file + kPlayersAt + side * kPlayerStride;
		out.players[side].steamId = ReadBig<uint64_t>(player);
		out.players[side].chara = static_cast<int>(ReadBig<uint32_t>(player + kPlayerCharaAt));
	}

	return true;
}

bool ReplayFile::IsWhole(const std::vector<uint8_t>& file)
{
	Info info;

	return ReadHeader(file, info) && info.fileBytes == file.size() &&
		file.size() <= kPayloadAt + kMaxPayload + kTailBytes;
}

bool ReplayFile::ToGameRecord(const std::vector<uint8_t>& file, std::vector<uint8_t>& out)
{
	out.clear();

	if (!IsWhole(file))
		return false;

	out.assign(kRecordBytes, 0);

	const uint8_t* const from = file.data();
	uint8_t* const to = out.data();
	const uint32_t payload = ReadBig<uint32_t>(from + kPayloadSizeAt);

	CopyBig<uint32_t>(from, to, sizeof(uint32_t));
	std::memcpy(to + sizeof(uint32_t), from + sizeof(uint32_t), kAuthorAt - sizeof(uint32_t));
	CopyBig<uint64_t>(from + kAuthorAt, to + kAuthorAt, sizeof(uint64_t));
	CopyBig<uint16_t>(from + kFlagsAt, to + kFlagsAt, kPayloadSizeAt - kFlagsAt);
	std::memcpy(to + kRecordPayloadSizeAt, &payload, sizeof(payload));
	to[kRecordProtectedAt] = ReadBig<uint32_t>(from + kProtectedAt) == 1 ? 1 : 0;
	CopyBig<uint32_t>(from + kResultsAt, to + kRecordResultsAt, kPlayersAt - kResultsAt);

	for (int side = 0; side < kPlayers; ++side)
		CopyPlayer(from + kPlayersAt + side * kPlayerStride, to + kRecordPlayersAt + side * kPlayerStride);

	std::memcpy(to + kRecordPayloadAt, from + kPayloadAt, payload);
	CopyBig<uint16_t>(from + kPayloadAt + payload, to + kRecordTailAt, kTailBytes);
	return true;
}
