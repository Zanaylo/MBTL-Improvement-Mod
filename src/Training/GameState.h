#pragma once

#include <cstdint>

namespace GameState
{
	void NoteBattleStep();

	bool IsBattleRunning();
	bool IsOnlineKnown();
	bool IsOnline();
	bool IsGamePaused();
	bool IsTraining();
	bool IsReplay();

	int Mode();
	int SubMode();
	int LoadedCharacter(int side);
	uint32_t FrameCounter();

	bool AllowsTrainingTools();
	bool IsOfflineTraining();
	const char* StatusText();
}
