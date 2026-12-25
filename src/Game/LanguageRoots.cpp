#include "Game/LanguageRoots.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

namespace TextOff = GameOffsets::GameText;

static_assert(LanguageRoots::kSlots == TextOff::kSearchRoots, "the game keeps four search roots");

const char* g_roots = nullptr;

const char* Locate()
{
	const std::vector<uint8_t*> hits = ImageScanner::FindBytes(ImageScanner::Code(), TextOff::kCopyLanguageRoot,
		sizeof(TextOff::kCopyLanguageRoot));
	if (hits.size() != 1 ||
		std::memcmp(hits.front() + sizeof(TextOff::kCopyLanguageRoot) + sizeof(uint32_t), TextOff::kLeaRoots,
			sizeof(TextOff::kLeaRoots)) != 0)
	{
		return nullptr;
	}

	const uintptr_t roots = ImageScanner::ReadDword(hits.front() + TextOff::kLeaRootsAt + sizeof(TextOff::kLeaRoots));
	return ImageScanner::InData(roots) ? reinterpret_cast<const char*>(roots) : nullptr;
}

}

bool LanguageRoots::Initialize()
{
	if (g_roots != nullptr)
		return true;

	if (!ImageScanner::Initialize())
		return false;

	g_roots = Locate();
	if (g_roots == nullptr)
	{
		LOG("LanguageRoots: not found in this game version, language folders are ignored");
		return false;
	}

	Anchors::Record("Language roots", reinterpret_cast<uintptr_t>(g_roots), "language folders in mods, menu text");
	return true;
}

const char* LanguageRoots::At(int slot)
{
	if (g_roots == nullptr || slot < 0 || slot >= kSlots)
		return nullptr;

	const char* const root = g_roots + slot * TextOff::kSearchRootStride;
	return std::strncmp(root, TextOff::kLanguagePrefix, std::strlen(TextOff::kLanguagePrefix)) == 0 ? root : nullptr;
}
