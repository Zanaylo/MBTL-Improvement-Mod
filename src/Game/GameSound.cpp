#include "Game/GameSound.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <cstdint>
#include <cstring>

namespace {

namespace Off = GameOffsets::GameSound;

using PlaySound_t = int(__thiscall*)(void* manager, const char* bank, int index, int flag);

PlaySound_t g_playSound = nullptr;
void* g_manager = nullptr;
const char* g_bank = nullptr;

bool MatchesHelper(const uint8_t* site)
{
	return site[Off::kLoadManagerAt] == Off::kLoadEcxImm && site[Off::kCallAt] == Off::kCall &&
		site[Off::kReturnAt] == Off::kReturn;
}

bool Resolve()
{
	for (uint8_t* bank : ImageScanner::FindString(Off::kBank))
	{
		uint8_t pattern[sizeof(Off::kPushConfirm) + 1 + sizeof(uint32_t)] = {};
		std::memcpy(pattern, Off::kPushConfirm, sizeof(Off::kPushConfirm));
		pattern[sizeof(Off::kPushConfirm)] = Off::kPushImm32;
		const auto bankAddress = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bank));
		std::memcpy(pattern + sizeof(Off::kPushConfirm) + 1, &bankAddress, sizeof(bankAddress));

		for (uint8_t* site : ImageScanner::FindBytes(ImageScanner::Code(), pattern, sizeof(pattern)))
		{
			if (!MatchesHelper(site))
				continue;

			auto* const manager = reinterpret_cast<void*>(ImageScanner::ReadDword(site + Off::kLoadManagerAt + 1));
			auto* const play = reinterpret_cast<PlaySound_t>(ImageScanner::CallTargetOf(site + Off::kCallAt));
			if (g_playSound != nullptr && (play != g_playSound || manager != g_manager))
				return false;

			g_playSound = play;
			g_manager = manager;
			g_bank = reinterpret_cast<const char*>(bank);
		}
	}

	return g_playSound != nullptr && ImageScanner::InData(reinterpret_cast<uintptr_t>(g_manager));
}

void Play(int sound)
{
	if (g_playSound != nullptr)
		g_playSound(g_manager, g_bank, sound, 0);
}

}

bool GameSound::Install()
{
	if (g_playSound != nullptr)
		return true;

	if (!ImageScanner::Initialize() || !Resolve())
	{
		g_playSound = nullptr;
		LOG("GameSound: the menu sound player was not found, the mod plays no menu sounds");
		return false;
	}

	Anchors::Record("Play menu sound", reinterpret_cast<uintptr_t>(g_playSound), "confirm sound on save");
	LOG("GameSound: ready (play=%p manager=%p)", reinterpret_cast<void*>(g_playSound), g_manager);
	return true;
}

void GameSound::PlayConfirm()
{
	Play(Off::kConfirmSound);
}

void GameSound::PlayCursor()
{
	Play(Off::kCursorSound);
}
