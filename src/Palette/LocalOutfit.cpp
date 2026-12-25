#include "Palette/LocalOutfit.h"

#include "Core/interfaces.h"
#include "Network/RoomPalettes.h"
#include "Palette/CharaLook.h"
#include "Palette/Characters.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteFile.h"
#include "Palette/PaletteLibrary.h"

#include <windows.h>

#include <string>

namespace {

namespace Codec = RoomPaletteCodec;

struct Source
{
	std::string path;
	uint64_t written;

	bool operator==(const Source& other) const { return path == other.path && written == other.written; }
};

Codec::Outfit g_outfit = {};
Source g_sources[Codec::kMembers] = {};
bool g_shared = false;

uint64_t WrittenAt(const std::string& path)
{
	WIN32_FILE_ATTRIBUTE_DATA data = {};

	if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data) == FALSE)
		return 0;

	return (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
}

Source SourceOf(int picked, int member, const CharaLook::Look& look)
{
	const int chara = Characters::MemberOf(picked, member);
	const std::string& file = look.files[member];

	if (chara < 0 || file.empty())
		return {};

	const std::string path = PaletteLibrary::PathOf(chara, file.c_str());
	return { path, WrittenAt(path) };
}

void LoadMember(int member)
{
	static PaletteFile::Content content;

	if (g_sources[member].path.empty() || !PaletteFile::Load(g_sources[member].path, content))
		return;

	for (int sub = 0; sub < Codec::kSubs; ++sub)
	{
		if ((content.subMask & (1u << sub)) != 0)
			g_outfit.Put(member, sub, content.pages[sub]);
	}
}

bool Refresh(int picked)
{
	const CharaLook::Look look = PaletteChoice::LastLook(LookMemory::Slot::Online, picked);
	bool changed = picked != g_outfit.picked;

	for (int member = 0; member < Codec::kMembers; ++member)
	{
		const Source source = SourceOf(picked, member, look);
		changed = changed || !(source == g_sources[member]);
		g_sources[member] = source;
	}

	if (!changed)
		return false;

	g_outfit = {};
	g_outfit.picked = picked;

	for (int member = 0; member < Codec::kMembers; ++member)
		LoadMember(member);

	return true;
}

}

void LocalOutfit::RefreshShared(int picked)
{
	const bool share = g_settings.sharePalettes;

	if (Refresh(picked) || share != g_shared)
		RoomPalettes::SetLocal(share ? Codec::Encode(g_outfit) : std::string());

	g_shared = share;
}

const RoomPaletteCodec::Outfit& LocalOutfit::Current()
{
	return g_outfit;
}
