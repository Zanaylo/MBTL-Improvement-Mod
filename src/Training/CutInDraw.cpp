#include "Training/CutInDraw.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Training/BattleMap.h"
#include "Training/CharacterDraw.h"
#include "Training/GameState.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

namespace Draw = GameOffsets::Draw;

using BlackoutDraw_t = void(__cdecl*)();

BlackoutDraw_t oBlackoutDraw = nullptr;
void* oBlackoutAlpha = nullptr;

uintptr_t g_activeIndex = 0;
uintptr_t g_entriesBegin = 0;
uintptr_t g_fadeSlots[Draw::kBlackoutFadeSlots] = {};
size_t g_entryStride = 0;

bool g_drawHooked = false;
bool g_alphaHooked = false;
const char* g_status = "does not work in this game version";

bool TeamSelected(int team)
{
	if (team == 0)
		return g_settings.hideExFlashPlayer1;

	if (team == 1)
		return g_settings.hideExFlashPlayer2;

	return g_settings.hideExFlashPlayer1 && g_settings.hideExFlashPlayer2;
}

bool ActiveTeamHidden()
{
	if (g_settings.hideExFlashPlayer1 && g_settings.hideExFlashPlayer2)
		return true;

	if (!g_settings.hideExFlashPlayer1 && !g_settings.hideExFlashPlayer2)
		return false;

	if (g_activeIndex == 0 || g_entriesBegin == 0 || g_entryStride == 0)
		return false;

	int32_t activeIndex = -1;
	if (TryRead(g_activeIndex, activeIndex) && activeIndex >= 0)
	{
		uintptr_t begin = 0;
		int32_t team = -1;
		const uintptr_t entry = TryRead(g_entriesBegin, begin) && begin != 0
			? begin + static_cast<uintptr_t>(activeIndex) * g_entryStride
			: 0;

		return entry != 0 && TryRead(entry + Draw::kBlackoutEntryTeam, team) && TeamSelected(team);
	}

	for (uintptr_t slot : g_fadeSlots)
	{
		uintptr_t fade = 0;
		int32_t done = 1;
		int32_t team = -1;

		if (slot == 0 || !TryRead(slot, fade) || fade == 0)
			continue;
		if (!TryRead(fade + Draw::kBlackoutEntryDone, done) || done != 0)
			continue;
		if (TryRead(fade + Draw::kBlackoutEntryTeam, team) && TeamSelected(team))
			return true;
	}

	return false;
}

bool __cdecl ShouldHide()
{
	return CutInDraw::IsHidingActive() && ActiveTeamHidden();
}

uint8_t* ResolveBlackoutDraw(const std::vector<uint8_t*>& updateCalls)
{
	std::vector<uint8_t*> found;

	for (uint8_t* function : ImageScanner::FunctionsReferencing(ImageScanner::FindString(Draw::kBlackoutAnchor)))
	{
		if (std::find(updateCalls.begin(), updateCalls.end(), function) == updateCalls.end())
			continue;
		if (!ImageScanner::ReturnsWith(function, 0))
			continue;

		found.push_back(function);
	}

	if (found.size() == 1)
		return found.front();

	LOG("CutInDraw: blackout draw has %u candidate(s), expected exactly one", static_cast<unsigned>(found.size()));
	return nullptr;
}

uint8_t* ResolveBlackoutAlpha(const std::vector<uint8_t*>& updateCalls)
{
	const uint8_t* const objectDraw = CharacterDraw::ObjectDrawAddress();
	if (!objectDraw)
		return nullptr;

	const size_t length = ImageScanner::FunctionLength(objectDraw);
	if (length < sizeof(Draw::kNoRenderBlackOutTest))
		return nullptr;

	std::vector<uint8_t*> found;

	for (size_t i = 0; i + sizeof(Draw::kNoRenderBlackOutTest) <= length; ++i)
	{
		if (std::memcmp(objectDraw + i, Draw::kNoRenderBlackOutTest, sizeof(Draw::kNoRenderBlackOutTest)) != 0)
			continue;

		const size_t start = i + sizeof(Draw::kNoRenderBlackOutTest);
		const size_t end = (std::min)(length, start + Draw::kBlackoutAlphaWindow);

		for (size_t k = start; k < end; ++k)
		{
			uint8_t* const target = ImageScanner::CallTargetOf(objectDraw + k);
			if (!target)
				continue;

			if (std::find(updateCalls.begin(), updateCalls.end(), target) != updateCalls.end() &&
				ImageScanner::ReturnsWith(target, 0) &&
				std::find(found.begin(), found.end(), target) == found.end())
			{
				found.push_back(target);
			}

			break;
		}
	}

	if (found.size() == 1)
		return found.front();

	LOG("CutInDraw: blackout alpha has %u candidate(s), expected exactly one", static_cast<unsigned>(found.size()));
	return nullptr;
}

void ResolveBlackoutState(const uint8_t* alpha)
{
	if (!alpha)
		return;

	const size_t length = ImageScanner::FunctionLength(alpha);
	std::vector<uintptr_t> globals;
	size_t stride = 0;

	for (size_t i = 0; i + 1 + sizeof(uint32_t) <= length; ++i)
	{
		if (alpha[i] == Draw::kBlackoutLoadEax)
		{
			const uintptr_t value = ImageScanner::ReadDword(alpha + i + 1);
			if (ImageScanner::InData(value))
				globals.push_back(value);
		}

		if (stride == 0 && i + sizeof(Draw::kBlackoutImul) + 1 <= length &&
			std::memcmp(alpha + i, Draw::kBlackoutImul, sizeof(Draw::kBlackoutImul)) == 0)
		{
			stride = alpha[i + sizeof(Draw::kBlackoutImul)];
		}
	}

	if (globals.size() != Draw::kBlackoutGlobals || stride == 0 || globals[1] != globals[0] + sizeof(uint32_t))
		return;

	g_activeIndex = globals[0];
	g_entriesBegin = globals[1];
	g_entryStride = stride;

	for (size_t i = 0; i < Draw::kBlackoutFadeSlots; ++i)
		g_fadeSlots[i] = globals[2 + i];
}

void __cdecl HookedBlackoutDraw()
{
	if (ShouldHide())
		return;

	oBlackoutDraw();
}

// Game's LTCG helper returns blackout alpha in xmm0 and callers rely on edx surviving.
__declspec(naked) void HookedBlackoutAlpha()
{
	__asm
	{
		push ecx
		push edx
		call ShouldHide
		pop edx
		pop ecx
		test al, al
		jz call_original
		xorps xmm0, xmm0
		ret
	call_original:
		jmp dword ptr [oBlackoutAlpha]
	}
}

}

void CutInDraw::Install()
{
	const uint8_t* const update = BattleMap::Addresses().battleUpdate;
	if (!update)
	{
		LOG("CutInDraw: %s", g_status);
		return;
	}

	const std::vector<uint8_t*> updateCalls = ImageScanner::CallTargets(update);
	uint8_t* const draw = ResolveBlackoutDraw(updateCalls);
	uint8_t* const alpha = ResolveBlackoutAlpha(updateCalls);
	ResolveBlackoutState(alpha);

	Anchors::Record("Blackout draw", reinterpret_cast<uintptr_t>(draw), "hide EX flash background");
	Anchors::Record("Blackout alpha", reinterpret_cast<uintptr_t>(alpha), "keep stage visible during EX flash");
	Anchors::Record("Blackout active index", g_activeIndex, "per-player EX flash filter");

	if (!draw)
	{
		LOG("CutInDraw: %s", g_status);
		return;
	}

	g_drawHooked = HookManager::CreateHook(draw, reinterpret_cast<void*>(&HookedBlackoutDraw),
		reinterpret_cast<void**>(&oBlackoutDraw), "blackout draw");

	if (alpha)
	{
		g_alphaHooked = HookManager::CreateHook(alpha, reinterpret_cast<void*>(&HookedBlackoutAlpha),
			&oBlackoutAlpha, "blackout alpha");
	}

	g_status = g_drawHooked ? "" : "could not start";
	LOG("CutInDraw: %s%s", g_drawHooked ? "ready" : g_status, g_drawHooked && g_alphaHooked ? " (with stage keep)" : "");
}

bool CutInDraw::IsAvailable()
{
	return g_drawHooked;
}

bool CutInDraw::IsHidden()
{
	return g_settings.hideExFlash;
}

bool CutInDraw::IsHidingActive()
{
	return g_settings.hideExFlash && GameState::IsOnlineKnown() && !GameState::IsOnline();
}

void CutInDraw::SetHidden(bool hidden)
{
	g_settings.hideExFlash = hidden;
	Settings::SaveBool("Training", "HideExFlash", hidden);
}

bool CutInDraw::PlayerHidden(int player)
{
	if (player == 0)
		return g_settings.hideExFlashPlayer1;

	if (player == 1)
		return g_settings.hideExFlashPlayer2;

	return false;
}

void CutInDraw::SetPlayerHidden(int player, bool hidden)
{
	if (player == 0)
	{
		g_settings.hideExFlashPlayer1 = hidden;
		Settings::SaveBool("Training", "HideExFlashPlayer1", hidden);
		return;
	}

	if (player == 1)
	{
		g_settings.hideExFlashPlayer2 = hidden;
		Settings::SaveBool("Training", "HideExFlashPlayer2", hidden);
	}
}

bool CutInDraw::HidesPortrait(int team)
{
	return IsHidingActive() && TeamSelected(team);
}

const char* CutInDraw::StatusText()
{
	return g_status;
}
