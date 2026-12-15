#include "Replay/ReplayFileNames.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

constexpr size_t kPlayerChars = 24;
constexpr size_t kDayChars = 8;
constexpr size_t kNativeDigitsAt = 2;
constexpr size_t kNativeDigits = 12;
constexpr const char* kNativePrefix = "cs";
constexpr const char* kVersus = "_vs_";
constexpr const char* kRefused = "\\/:*?\"<>|()[]{}";
constexpr const char* kSides[ReplayFile::kPlayers] = { "P1", "P2" };

constexpr const char* kCodes[] = {
	"ARC", "HIS", "AKI", "SHI", "KOH", "ROA", "KOU", "MAI", "NOE", "VLO", "RED", "CIE",
	"SAB", "MIY", "DAN", "AOK", "POW", "MAR", "SIS", "NEC", "MAS", "USH", "EDM",
};
constexpr int kCodeCount = static_cast<int>(sizeof(kCodes) / sizeof(kCodes[0]));

std::string CodeOf(int chara)
{
	if (chara >= 0 && chara < kCodeCount)
		return kCodes[chara];

	return std::to_string(chara);
}

int CharaOf(const std::string& code)
{
	const auto found = std::find(std::begin(kCodes), std::end(kCodes), code);

	if (found != std::end(kCodes))
		return static_cast<int>(found - std::begin(kCodes));

	int chara = ReplayFile::kNobody;
	return sscanf_s(code.c_str(), "%d", &chara) == 1 ? chara : ReplayFile::kNobody;
}

bool IsKept(char letter)
{
	const unsigned char code = static_cast<unsigned char>(letter);
	return code >= 0x20 && code < 0x7F && std::strchr(kRefused, letter) == nullptr;
}

std::string ForFileName(const std::string& player)
{
	std::string out;

	for (const char letter : player)
	{
		if (!IsKept(letter) || out.size() >= kPlayerChars)
			continue;

		const char kept = letter == ' ' ? '-' : letter;

		if (kept != '-' || out.empty() || out.back() != '-')
			out.push_back(kept);
	}

	while (!out.empty() && (out.back() == '.' || out.back() == '-'))
		out.pop_back();

	return out;
}

std::string SideText(const ReplayFile::Info& info, const std::string& player, int side)
{
	const std::string name = ForFileName(player);
	return (name.empty() ? kSides[side] : name) + "(" + CodeOf(info.players[side].chara) + ")";
}

void ParseSide(const std::string& text, int side, ReplayFileNames::Parts& out)
{
	const size_t open = text.rfind('(');
	const size_t close = text.rfind(')');
	out.players[side] = text.substr(0, open);

	if (open != std::string::npos && close != std::string::npos && close > open)
		out.charas[side] = CharaOf(text.substr(open + 1, close - open - 1));
}

size_t ParseStamp(const std::string& file, ReplayFileNames::Parts& out)
{
	SYSTEMTIME time = {};
	int number = 0;
	int used = 0;

	const int read = sscanf_s(file.c_str(), "%4hu%2hu%2hu-%2hu%2hu%2hu_%3d_%n", &time.wYear, &time.wMonth, &time.wDay,
		&time.wHour, &time.wMinute, &time.wSecond, &number, &used);

	if (read != 7 || used == 0)
		return 0;

	out.time = time;
	out.hasTime = true;
	out.number = number;
	return static_cast<size_t>(used);
}

bool StartsWith(const std::string& text, const std::string& start)
{
	return text.compare(0, start.size(), start) == 0;
}

}

std::string ReplayFileNames::Stamp(const SYSTEMTIME& time)
{
	char text[32] = {};
	sprintf_s(text, "%04u%02u%02u-%02u%02u%02u_", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute,
		time.wSecond);
	return text;
}

std::string ReplayFileNames::Compose(const ReplayFile::Info& info, const std::string (&players)[ReplayFile::kPlayers],
	int number)
{
	char order[16] = {};
	sprintf_s(order, "%03d_", number);

	return Stamp(info.time) + order + SideText(info, players[0], 0) + kVersus + SideText(info, players[1], 1) + kExtension;
}

ReplayFileNames::Parts ReplayFileNames::Parse(const std::string& file)
{
	Parts out;
	const std::string stem = file.substr(0, file.rfind('.'));
	const std::string sides = stem.substr((std::min)(stem.size(), ParseStamp(file, out)));
	const size_t versus = sides.find(kVersus);

	if (versus == std::string::npos)
	{
		out.players[0] = sides;
		return out;
	}

	ParseSide(sides.substr(0, versus), 0, out);
	ParseSide(sides.substr(versus + std::strlen(kVersus)), 1, out);
	return out;
}

bool ReplayFileNames::HasStamp(const std::vector<std::string>& files, const SYSTEMTIME& time)
{
	const std::string stamp = Stamp(time);
	return std::any_of(files.begin(), files.end(), [&](const std::string& file) { return StartsWith(file, stamp); });
}

int ReplayFileNames::NextNumber(const std::vector<std::string>& files, const SYSTEMTIME& time)
{
	const std::string day = Stamp(time).substr(0, kDayChars);
	int last = 0;

	for (const std::string& file : files)
	{
		if (StartsWith(file, day))
			last = (std::max)(last, Parse(file).number);
	}

	return last + 1;
}

std::string ReplayFileNames::NativeName(const SYSTEMTIME& time)
{
	char text[32] = {};
	sprintf_s(text, "%s%02u%02u%02u%02u%02u%02u%s", kNativePrefix, time.wYear % 100u, time.wMonth, time.wDay, time.wHour,
		time.wMinute, time.wSecond, kExtension);
	return text;
}

bool ReplayFileNames::IsNativeName(const std::string& file)
{
	if (file.size() != kNativeDigitsAt + kNativeDigits + std::strlen(kExtension) || !StartsWith(file, kNativePrefix))
		return false;

	if (file.compare(kNativeDigitsAt + kNativeDigits, std::string::npos, kExtension) != 0)
		return false;

	return std::all_of(file.begin() + kNativeDigitsAt, file.begin() + kNativeDigitsAt + kNativeDigits,
		[](char letter) { return letter >= '0' && letter <= '9'; });
}

std::vector<std::string> ReplayFileNames::NativeNewerThan(const std::vector<std::string>& files, const std::string& last)
{
	std::vector<std::string> newer;

	for (const std::string& file : files)
	{
		if (IsNativeName(file) && file > last)
			newer.push_back(file);
	}

	std::sort(newer.begin(), newer.end());
	return newer;
}
