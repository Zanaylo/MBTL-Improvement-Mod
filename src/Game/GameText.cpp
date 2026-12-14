#include "Game/GameText.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/ImageScanner.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

namespace TextOff = GameOffsets::GameText;

using LookupFn = const char*(__fastcall*)(void* table, void* unused, const char* text, int* consumed);

constexpr UINT kJapanese = 932;
constexpr UINT kWestern = 1252;
constexpr int kWideCapacity = 512;
constexpr unsigned char kFirstNonAscii = 0x80;

struct LanguageCodePage
{
	const char* root;
	UINT codePage;
};

// Portuguese menu text measured as code page 1252 (2026-12-14); the Asian code pages are not measured yet.
const LanguageCodePage kLanguageCodePages[] = {
	{ "___English/", kWestern },
	{ "___Spanish/", kWestern },
	{ "___French/", kWestern },
	{ "___Portuguese/", kWestern },
	{ "___Korean/", 949 },
	{ "___S_Chinese/", 936 },
	{ "___T_Chinese/", 950 },
};

void* g_keyGuideTable = nullptr;
const char* g_searchRoots = nullptr;
void* g_replaceTable = nullptr;
void** g_currentReplaceTable = nullptr;

void* TableLoadedFrom(const char* path)
{
	for (uint8_t* name : ImageScanner::FindString(path))
	{
		for (uint8_t* site : ImageScanner::FindReferencesTo(name))
		{
			if (*(site - 1) != TextOff::kPushImm || site[sizeof(uint32_t)] != TextOff::kLoadEcxImm)
				continue;

			const uintptr_t table = ImageScanner::ReadDword(site + sizeof(uint32_t) + 1);
			if (ImageScanner::InData(table))
				return reinterpret_cast<void*>(table);
		}
	}

	return nullptr;
}

void** CurrentTableSlot(void* table)
{
	const size_t storeLength = sizeof(TextOff::kStoreGlobalImm) + sizeof(uint32_t);

	for (uint8_t* site : ImageScanner::FindReferencesTo(static_cast<uint8_t*>(table)))
	{
		if (std::memcmp(site - storeLength, TextOff::kStoreGlobalImm, sizeof(TextOff::kStoreGlobalImm)) != 0)
			continue;

		const uintptr_t slot = ImageScanner::ReadDword(site - sizeof(uint32_t));
		if (ImageScanner::InData(slot))
			return reinterpret_cast<void**>(slot);
	}

	return nullptr;
}

const char* Lookup(void* table, const char* text, int& consumed)
{
	if (table == nullptr)
		return nullptr;

	void* const* const vtable = *static_cast<void* const* const*>(table);
	if (vtable == nullptr || !IsInGameModule(reinterpret_cast<uintptr_t>(vtable[TextOff::kLookupSlot])))
		return nullptr;

	consumed = 0;
	return reinterpret_cast<LookupFn>(vtable[TextOff::kLookupSlot])(table, nullptr, text, &consumed);
}

const char* Replacement(const char* tag, int& consumed)
{
	const char* const keyGuide = Lookup(g_keyGuideTable, tag, consumed);
	if (keyGuide != nullptr)
		return keyGuide;

	void* const current = g_currentReplaceTable != nullptr && *g_currentReplaceTable != nullptr
		? *g_currentReplaceTable
		: g_replaceTable;
	return Lookup(current, tag, consumed);
}

size_t Append(char* out, size_t room, const char* text)
{
	size_t written = 0;
	while (text[written] != '\0' && written + 1 < room)
	{
		out[written] = text[written];
		++written;
	}

	return written;
}

void Expand(const char* source, char* out, size_t capacity)
{
	size_t length = 0;

	while (*source != '\0' && length + 1 < capacity)
	{
		int consumed = 0;
		const char* const replacement = *source == TextOff::kTagOpen ? Replacement(source, consumed) : nullptr;

		if (replacement == nullptr || consumed <= 0)
		{
			out[length++] = *source++;
			continue;
		}

		length += Append(out + length, capacity - length, replacement);
		source += consumed;
	}

	out[length] = '\0';
}

const char* SearchRootsOf()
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

UINT LanguageCodePageOf(const char* root)
{
	for (const LanguageCodePage& language : kLanguageCodePages)
	{
		if (std::strncmp(root, language.root, std::strlen(language.root)) == 0)
			return language.codePage;
	}

	return 0;
}

UINT CurrentCodePage()
{
	if (g_searchRoots == nullptr)
		return kJapanese;

	for (int i = 0; i < TextOff::kSearchRoots; ++i)
	{
		const char* const root = g_searchRoots + i * TextOff::kSearchRootStride;
		if (std::strncmp(root, TextOff::kLanguagePrefix, std::strlen(TextOff::kLanguagePrefix)) != 0)
			continue;

		const UINT codePage = LanguageCodePageOf(root);
		if (codePage != 0)
			return codePage;
	}

	return kJapanese;
}

bool IsAscii(const char* text)
{
	for (const unsigned char* at = reinterpret_cast<const unsigned char*>(text); *at != '\0'; ++at)
	{
		if (*at >= kFirstNonAscii)
			return false;
	}

	return true;
}

}

bool GameText::Initialize()
{
	if (g_keyGuideTable != nullptr)
		return true;

	if (!ImageScanner::Initialize())
		return false;

	g_keyGuideTable = TableLoadedFrom(TextOff::kKeyGuideTableAnchor);
	g_replaceTable = TableLoadedFrom(TextOff::kReplaceTableAnchor);
	g_currentReplaceTable = g_replaceTable != nullptr ? CurrentTableSlot(g_replaceTable) : nullptr;
	g_searchRoots = SearchRootsOf();

	LOG("GameText: key guide table %p, replace table %p, current replace slot %p, language roots %p",
		g_keyGuideTable, g_replaceTable, static_cast<void*>(g_currentReplaceTable),
		static_cast<const void*>(g_searchRoots));

	if (g_keyGuideTable == nullptr || g_replaceTable == nullptr)
		return false;

	Anchors::Record("GameText key guide", reinterpret_cast<uintptr_t>(g_keyGuideTable), "menu tag words");
	Anchors::Record("GameText replace", reinterpret_cast<uintptr_t>(g_replaceTable), "menu tag words");
	return true;
}

void GameText::ResolveTags(const char* source, char* out, size_t capacity)
{
	if (out == nullptr || capacity == 0)
		return;

	out[0] = '\0';
	if (source == nullptr)
		return;

	__try
	{
		Expand(source, out, capacity);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		strncpy_s(out, capacity, source, _TRUNCATE);
	}
}

void GameText::ToUtf8(const char* source, char* out, size_t capacity)
{
	if (out == nullptr || capacity == 0)
		return;

	out[0] = '\0';
	if (source == nullptr)
		return;

	if (IsAscii(source))
	{
		strncpy_s(out, capacity, source, _TRUNCATE);
		return;
	}

	wchar_t wide[kWideCapacity] = {};
	int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, source, -1, wide, kWideCapacity);
	if (length <= 0)
		length = MultiByteToWideChar(CurrentCodePage(), 0, source, -1, wide, kWideCapacity);

	if (length <= 0 ||
		WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, static_cast<int>(capacity), nullptr, nullptr) <= 0)
	{
		strncpy_s(out, capacity, source, _TRUNCATE);
	}
}
