#include "Network/SteamNames.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Network/SteamInterfaces.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace {

constexpr const char* kFile = "SteamNames.txt";
constexpr const char* kUnknown = "[unknown]";
constexpr DWORD kAskAgainMs = 20000;
constexpr size_t kMaxNameBytes = 128;
constexpr size_t kMaxNames = 4096;


std::map<uint64_t, std::string> g_names;
std::map<uint64_t, DWORD> g_asked;
bool g_fileRead = false;

std::string OneLine(const char* text)
{
	std::string out(text, strnlen(text, kMaxNameBytes));

	for (char& letter : out)
	{
		if (static_cast<unsigned char>(letter) < 0x20 || letter == 0x7F)
			letter = ' ';
	}

	return out;
}

void ReadFile()
{
	if (g_fileRead)
		return;

	g_fileRead = true;
	FILE* file = nullptr;

	if (fopen_s(&file, GetModRootPath(kFile).c_str(), "r") != 0 || file == nullptr)
		return;

	char line[256] = {};

	while (g_names.size() < kMaxNames && fgets(line, sizeof(line), file) != nullptr)
	{
		char* const separator = strchr(line, '\t');

		if (separator == nullptr)
			continue;

		separator[1 + strcspn(separator + 1, "\r\n")] = '\0';
		const uint64_t id = _strtoui64(line, nullptr, 10);

		if (id != 0 && separator[1] != '\0')
			g_names[id] = OneLine(separator + 1);
	}

	fclose(file);
	LOG("SteamNames: %d name(s) read", SteamNames::Known());
}

void Append(uint64_t steamId, const std::string& name)
{
	FILE* file = nullptr;

	if (fopen_s(&file, GetModRootPath(kFile).c_str(), "a") != 0 || file == nullptr)
		return;

	fprintf(file, "%llu\t%s\n", static_cast<unsigned long long>(steamId), name.c_str());
	fclose(file);
}

bool AskedLately(uint64_t steamId)
{
	const auto asked = g_asked.find(steamId);
	return asked != g_asked.end() && GetTickCount() - asked->second < kAskAgainMs;
}

}

std::string SteamNames::Resolve(uint64_t steamId)
{
	if (steamId == 0)
		return std::string();

	ReadFile();
	const auto known = g_names.find(steamId);

	if (known != g_names.end())
		return known->second;

	if (g_names.size() >= kMaxNames || !SteamInterfaces::IsReady())
		return std::string();

	const char* const name = SteamInterfaces::GetPersonaName(steamId);

	if (name[0] != '\0' && strcmp(name, kUnknown) != 0)
	{
		const std::string clean = OneLine(name);
		g_names[steamId] = clean;
		g_asked.erase(steamId);
		Append(steamId, clean);
		return clean;
	}

	if (!AskedLately(steamId))
	{
		g_asked[steamId] = GetTickCount();
		SteamInterfaces::RequestPersonaName(steamId);
	}

	return std::string();
}

int SteamNames::Known()
{
	return static_cast<int>(g_names.size());
}
