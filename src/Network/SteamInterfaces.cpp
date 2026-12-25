#include "Network/SteamInterfaces.h"

#include "Core/logger.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>

namespace {

using Accessor_t = void*(__cdecl*)();
using GetSteamId_t = uint64_t(__cdecl*)(void*);
using GetPersonaName_t = const char*(__cdecl*)(void*, uint64_t);
using RequestUserInformation_t = bool(__cdecl*)(void*, uint64_t, bool);
using SetLobbyMemberData_t = void(__cdecl*)(void*, uint64_t, const char*, const char*);
using SetLobbyData_t = bool(__cdecl*)(void*, uint64_t, const char*, const char*);
using GetNumLobbyMembers_t = int(__cdecl*)(void*, uint64_t);
using GetLobbyOwner_t = uint64_t(__cdecl*)(void*, uint64_t);
using GetLobbyMemberByIndex_t = uint64_t(__cdecl*)(void*, uint64_t, int);
using GetLobbyMemberData_t = const char*(__cdecl*)(void*, uint64_t, uint64_t, const char*);
using GetLobbyData_t = const char*(__cdecl*)(void*, uint64_t, const char*);
using GetAuthSessionTicket_t = uint32_t(__cdecl*)(void*, void*, int, uint32_t*);
using CancelAuthTicket_t = void(__cdecl*)(void*, uint32_t);

constexpr const char* kUserAccessors[] = { "SteamAPI_SteamUser_v024", "SteamAPI_SteamUser_v023",
	"SteamAPI_SteamUser_v022", "SteamAPI_SteamUser_v021", "SteamAPI_SteamUser_v020", "SteamAPI_SteamUser_v019",
	"SteamAPI_SteamUser_v018", "SteamUser" };
constexpr const char* kFriendsAccessors[] = { "SteamAPI_SteamFriends_v017", "SteamAPI_SteamFriends_v018" };
constexpr const char* kMatchmakingAccessors[] = { "SteamAPI_SteamMatchmaking_v009" };

SRWLOCK g_initLock = SRWLOCK_INIT;
HMODULE g_steam = nullptr;
std::atomic<bool> g_ready{ false };

Accessor_t g_user = nullptr;
Accessor_t g_matchmaking = nullptr;
Accessor_t g_friends = nullptr;

GetSteamId_t g_getSteamId = nullptr;
GetPersonaName_t g_getPersonaName = nullptr;
RequestUserInformation_t g_requestUserInformation = nullptr;
SetLobbyMemberData_t g_setLobbyMemberData = nullptr;
SetLobbyData_t g_setLobbyData = nullptr;
GetNumLobbyMembers_t g_getNumLobbyMembers = nullptr;
GetLobbyOwner_t g_getLobbyOwner = nullptr;
GetLobbyMemberByIndex_t g_getLobbyMemberByIndex = nullptr;
GetLobbyMemberData_t g_getLobbyMemberData = nullptr;
GetLobbyData_t g_getLobbyData = nullptr;
GetAuthSessionTicket_t g_getAuthSessionTicket = nullptr;
CancelAuthTicket_t g_cancelAuthTicket = nullptr;

char g_status[192] = "not started";

template <typename T>
T Resolve(const char* name)
{
	return reinterpret_cast<T>(GetProcAddress(g_steam, name));
}

template <size_t N>
Accessor_t ResolveAny(const char* const (&names)[N])
{
	for (const char* name : names)
	{
		const Accessor_t accessor = Resolve<Accessor_t>(name);

		if (accessor != nullptr)
			return accessor;
	}

	return nullptr;
}

void* Call(Accessor_t accessor)
{
	if (accessor == nullptr)
		return nullptr;

	void* result = nullptr;

	__try
	{
		result = accessor();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		result = nullptr;
	}

	return result;
}

}

bool SteamInterfaces::Initialize()
{
	if (g_ready.load(std::memory_order_acquire))
		return true;

	AcquireSRWLockExclusive(&g_initLock);

	if (g_ready.load(std::memory_order_relaxed))
	{
		ReleaseSRWLockExclusive(&g_initLock);
		return true;
	}

	g_steam = GetModuleHandleA("steam_api.dll");

	if (g_steam == nullptr)
	{
		strncpy_s(g_status, "steam_api.dll is not loaded", _TRUNCATE);
		ReleaseSRWLockExclusive(&g_initLock);
		return false;
	}

	g_user = ResolveAny(kUserAccessors);
	g_matchmaking = ResolveAny(kMatchmakingAccessors);
	g_friends = ResolveAny(kFriendsAccessors);

	g_getSteamId = Resolve<GetSteamId_t>("SteamAPI_ISteamUser_GetSteamID");
	g_getAuthSessionTicket = Resolve<GetAuthSessionTicket_t>("SteamAPI_ISteamUser_GetAuthSessionTicket");
	g_cancelAuthTicket = Resolve<CancelAuthTicket_t>("SteamAPI_ISteamUser_CancelAuthTicket");
	g_getPersonaName = Resolve<GetPersonaName_t>("SteamAPI_ISteamFriends_GetFriendPersonaName");
	g_requestUserInformation = Resolve<RequestUserInformation_t>("SteamAPI_ISteamFriends_RequestUserInformation");
	g_setLobbyMemberData = Resolve<SetLobbyMemberData_t>("SteamAPI_ISteamMatchmaking_SetLobbyMemberData");
	g_setLobbyData = Resolve<SetLobbyData_t>("SteamAPI_ISteamMatchmaking_SetLobbyData");
	g_getNumLobbyMembers = Resolve<GetNumLobbyMembers_t>("SteamAPI_ISteamMatchmaking_GetNumLobbyMembers");
	g_getLobbyOwner = Resolve<GetLobbyOwner_t>("SteamAPI_ISteamMatchmaking_GetLobbyOwner");
	g_getLobbyMemberByIndex = Resolve<GetLobbyMemberByIndex_t>("SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex");
	g_getLobbyMemberData = Resolve<GetLobbyMemberData_t>("SteamAPI_ISteamMatchmaking_GetLobbyMemberData");
	g_getLobbyData = Resolve<GetLobbyData_t>("SteamAPI_ISteamMatchmaking_GetLobbyData");

	if (g_matchmaking == nullptr || g_setLobbyMemberData == nullptr || g_getNumLobbyMembers == nullptr)
	{
		strncpy_s(g_status, "steam_api.dll has no flat matchmaking exports", _TRUNCATE);
		LOG("SteamInterfaces: %s", g_status);
		ReleaseSRWLockExclusive(&g_initLock);
		return false;
	}

	sprintf_s(g_status, "flat API resolved%s", g_user != nullptr ? "" : ", own Steam id unavailable");
	g_ready.store(true, std::memory_order_release);
	ReleaseSRWLockExclusive(&g_initLock);
	LOG("SteamInterfaces: %s", g_status);
	return true;
}

bool SteamInterfaces::IsReady()
{
	return g_ready.load(std::memory_order_acquire);
}

uint64_t SteamInterfaces::GetOwnSteamId()
{
	if (!g_ready && !Initialize())
		return 0;

	void* const user = Call(g_user);

	if (user == nullptr || g_getSteamId == nullptr)
		return 0;

	uint64_t id = 0;

	__try
	{
		id = g_getSteamId(user);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		id = 0;
	}

	return id;
}

bool SteamInterfaces::GetAuthSessionTicket(std::vector<uint8_t>& out, uint32_t& outHandle)
{
	out.clear();
	outHandle = kNoAuthTicket;

	if (!g_ready && !Initialize())
		return false;

	void* const user = Call(g_user);

	if (user == nullptr || g_getAuthSessionTicket == nullptr)
		return false;

	uint8_t ticket[kAuthTicketMaxBytes] = {};
	uint32_t length = 0;
	uint32_t handle = kNoAuthTicket;

	__try
	{
		handle = g_getAuthSessionTicket(user, ticket, static_cast<int>(sizeof(ticket)), &length);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		handle = kNoAuthTicket;
	}

	if (handle == kNoAuthTicket || length == 0 || length > sizeof(ticket))
		return false;

	out.assign(ticket, ticket + length);
	outHandle = handle;
	return true;
}

void SteamInterfaces::CancelAuthTicket(uint32_t handle)
{
	if (handle == kNoAuthTicket || g_cancelAuthTicket == nullptr)
		return;

	void* const user = Call(g_user);

	if (user == nullptr)
		return;

	__try
	{
		g_cancelAuthTicket(user, handle);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

const char* SteamInterfaces::GetPersonaName(uint64_t steamId)
{
	if (!g_ready || g_getPersonaName == nullptr || steamId == 0)
		return "";

	void* const friends = Call(g_friends);

	if (friends == nullptr)
		return "";

	const char* name = nullptr;

	__try
	{
		name = g_getPersonaName(friends, steamId);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		name = nullptr;
	}

	return name != nullptr ? name : "";
}

void SteamInterfaces::RequestPersonaName(uint64_t steamId)
{
	if (!g_ready || g_requestUserInformation == nullptr || steamId == 0)
		return;

	void* const friends = Call(g_friends);

	if (friends == nullptr)
		return;

	__try
	{
		g_requestUserInformation(friends, steamId, true);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

bool SteamInterfaces::SetLobbyMemberData(uint64_t lobby, const char* key, const char* value)
{
	if (!g_ready || lobby == 0 || key == nullptr || value == nullptr)
		return false;

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return false;

	__try
	{
		g_setLobbyMemberData(matchmaking, lobby, key, value);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}

	return true;
}

bool SteamInterfaces::SetLobbyData(uint64_t lobby, const char* key, const char* value)
{
	if (!g_ready || g_setLobbyData == nullptr || lobby == 0 || key == nullptr || value == nullptr)
		return false;

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return false;

	__try
	{
		return g_setLobbyData(matchmaking, lobby, key, value);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

int SteamInterfaces::GetNumLobbyMembers(uint64_t lobby)
{
	if (!g_ready || lobby == 0)
		return 0;

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return 0;

	int count = 0;

	__try
	{
		count = g_getNumLobbyMembers(matchmaking, lobby);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		count = 0;
	}

	return count;
}

uint64_t SteamInterfaces::GetLobbyMemberByIndex(uint64_t lobby, int index)
{
	if (!g_ready || g_getLobbyMemberByIndex == nullptr || lobby == 0 || index < 0)
		return 0;

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return 0;

	uint64_t member = 0;

	__try
	{
		member = g_getLobbyMemberByIndex(matchmaking, lobby, index);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		member = 0;
	}

	return member;
}

const char* SteamInterfaces::GetLobbyMemberData(uint64_t lobby, uint64_t member, const char* key)
{
	if (!g_ready || g_getLobbyMemberData == nullptr || lobby == 0 || member == 0 || key == nullptr)
		return "";

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return "";

	const char* value = nullptr;

	__try
	{
		value = g_getLobbyMemberData(matchmaking, lobby, member, key);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		value = nullptr;
	}

	return value != nullptr ? value : "";
}

const char* SteamInterfaces::GetLobbyData(uint64_t lobby, const char* key)
{
	if (!g_ready || g_getLobbyData == nullptr || lobby == 0 || key == nullptr)
		return "";

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return "";

	const char* value = nullptr;

	__try
	{
		value = g_getLobbyData(matchmaking, lobby, key);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		value = nullptr;
	}

	return value != nullptr ? value : "";
}

uint64_t SteamInterfaces::GetLobbyOwner(uint64_t lobby)
{
	if (!g_ready || g_getLobbyOwner == nullptr || lobby == 0)
		return 0;

	void* const matchmaking = Call(g_matchmaking);

	if (matchmaking == nullptr)
		return 0;

	uint64_t owner = 0;

	__try
	{
		owner = g_getLobbyOwner(matchmaking, lobby);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		owner = 0;
	}

	return owner;
}

const char* SteamInterfaces::StatusText()
{
	return g_status;
}
