#pragma once

#include <windows.h>

#include <cstdint>

namespace NetLink
{
	enum Backend
	{
		Backend_None,
		Backend_Players,
		Backend_Spectator,
		Backend_Custom
	};

	enum State
	{
		State_Syncing,
		State_Synchronized,
		State_Running,
		State_Disconnected
	};

	struct Endpoint
	{
		uint64_t id;
		uint32_t state;
		int pending;
		int ping;
		int kbps;
		int localBehind;
		int remoteBehind;
	};

	struct Snapshot
	{
		DWORD tick;
		bool resolved;
		uint32_t session;
		uint32_t match;
		Backend backend;
		bool ggpoRead;
		bool custom;
		bool customSpectator;
		bool synchronizing;
		int players;
		int spectators;
		bool hasPeer;
		Endpoint peer;
		uint64_t lastPeer;
		DWORD peerSeenAt;
		uint64_t lobby;
		int ownSide;
		bool presentSeen;
	};

	struct CustomSession
	{
		Endpoint peer;
		int players;
		int spectators;
		bool synchronizing;
		bool isSpectator;
	};

	using CustomProvider = bool (*)(uintptr_t session, CustomSession& out);
	using ConfirmedFrameFn = int (__stdcall*)(uintptr_t session, void* user);
	using ReadConfirmedInputFn = bool (__stdcall*)(uintptr_t session, int frame, uint8_t* out32, void* user);

	constexpr DWORD kSessionHoldMs = 5000;

	bool Install();
	bool IsHooked();

	void SetCustomProvider(CustomProvider provider);
	void SetConfirmedInputProvider(ConfirmedFrameFn getFrame, ReadConfirmedInputFn readInput, void* user);
	int CustomConfirmedFrame(uintptr_t session);
	bool ReadCustomConfirmedInput(uintptr_t session, int frame, uint8_t* out32);
	void NotePlayer(int side, bool local, uint64_t steamId);

	void OnPresent();
	void Update();

	const Snapshot& Current();
	void Copy(Snapshot& out);

	bool InSession(const Snapshot& snapshot);
	bool InSession();

	bool HasPeer();
	uint64_t Peer();
	bool PeerSeenWithin(DWORD milliseconds);

	uint64_t Lobby();
	int OwnSide();
	bool ReadsGgpo();

	const char* StateName(uint32_t state);
}
