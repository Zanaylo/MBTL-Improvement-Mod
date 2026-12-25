#pragma once

#include <cstdint>
#include <vector>

namespace SteamInterfaces
{
	constexpr int kAuthTicketMaxBytes = 1024;
	constexpr uint32_t kNoAuthTicket = 0;

	bool Initialize();
	bool IsReady();

	uint64_t GetOwnSteamId();

	bool GetAuthSessionTicket(std::vector<uint8_t>& out, uint32_t& outHandle);
	void CancelAuthTicket(uint32_t handle);

	const char* GetPersonaName(uint64_t steamId);
	void RequestPersonaName(uint64_t steamId);

	bool SetLobbyMemberData(uint64_t lobby, const char* key, const char* value);

	int GetNumLobbyMembers(uint64_t lobby);
	uint64_t GetLobbyOwner(uint64_t lobby);
	uint64_t GetLobbyMemberByIndex(uint64_t lobby, int index);
	const char* GetLobbyMemberData(uint64_t lobby, uint64_t member, const char* key);
	bool SetLobbyData(uint64_t lobby, const char* key, const char* value);
	const char* GetLobbyData(uint64_t lobby, const char* key);

	const char* StatusText();
}
