#pragma once

#include "Network/ModHandshake.h"

#include <windows.h>

namespace MatchingLinkLog
{
	struct Sample
	{
		bool hasPeer;
		bool inLobby;
		bool ownCardIsOurs;
		bool opponentCardHasId;
		bool opponentPalette;
		ModHandshake::PeerState mod;
	};

	void NoteOpen(const Sample& sample, DWORD now);
	void NoteClosed(DWORD now);
}
