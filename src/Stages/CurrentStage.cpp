#include "Stages/CurrentStage.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"
#include "Training/GameState.h"

#include <algorithm>
#include <vector>

namespace {

namespace Tint = GameOffsets::Tint;

uintptr_t g_address = 0;

uintptr_t ResolveCurrentStage()
{
	const std::vector<uint8_t*> loaders = ImageScanner::FunctionsReferencing(ImageScanner::FindString(Tint::kLoaderAnchor));

	if (loaders.size() != 1)
		return 0;

	const uint8_t* const loader = loaders.front();
	const size_t length = ImageScanner::FunctionLength(loader);
	uint8_t store = 0;

	for (size_t i = 0; i + 2 <= length && i < Tint::kEntryWindow; ++i)
	{
		if (loader[i] != Tint::kMoveFromEcx || (loader[i + 1] & Tint::kFromEcxMask) != Tint::kFromEcxBase)
			continue;

		store = static_cast<uint8_t>((((loader[i + 1] >> 3) & 7) << 3) | Tint::kStoreGlobalModRm);
		break;
	}

	if (store == 0)
		return 0;

	std::vector<uintptr_t> globals;

	for (size_t i = 0; i + 2 + sizeof(uint32_t) <= length; ++i)
	{
		if (loader[i] != Tint::kStoreGlobal || loader[i + 1] != store)
			continue;

		const uintptr_t global = ImageScanner::ReadDword(loader + i + 2);

		if (ImageScanner::InData(global) && std::find(globals.begin(), globals.end(), global) == globals.end())
			globals.push_back(global);
	}

	return globals.size() == 1 ? globals.front() : 0;
}

}

void CurrentStage::Install()
{
	g_address = ResolveCurrentStage();
	Anchors::Record("Current stage number", g_address, "character tint, the stages window");

	if (g_address == 0)
		LOG("CurrentStage: the stage loader's store was not found, so the mod cannot tell which stage is loaded");
}

bool CurrentStage::IsAvailable()
{
	return g_address != 0;
}

bool CurrentStage::Read(int32_t& out)
{
	return g_address != 0 && TryRead(g_address, out);
}

int CurrentStage::InBattle()
{
	int32_t stage = kNone;

	if (!GameState::IsBattleRunning() || !Read(stage))
		return kNone;

	return stage;
}
