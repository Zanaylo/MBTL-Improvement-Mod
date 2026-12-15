#include "Palette/PalettePair.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Palette/Characters.h"
#include "Palette/EffectPaint.h"
#include "Palette/LivePalette.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PaletteOwner.h"
#include "Palette/PalettePaint.h"

#include <Windows.h>

#include <cstring>
#include <memory>

namespace {

constexpr const char* kOriginalTitle = "Original colours";

bool FileExists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string CompanionPath(int chara, const std::string& file)
{
	return PaletteLibrary::PathOf(chara, PaletteFile::CompanionOf(file).c_str());
}

bool ComposeOriginal(int chara, int sub, uint8_t* page)
{
	const std::unique_ptr<LivePalette::Colours> colours = std::make_unique<LivePalette::Colours>();

	LivePalette::Reset(*colours, chara, sub);
	return LivePalette::Compose(*colours, page);
}

bool Attach(int chara, const std::string& file, const PaletteFile::Content& content, std::string& outTitle)
{
	const std::string path = CompanionPath(chara, file);

	if (FileExists(path) && !MoveToRecycleBin(path))
	{
		LOG("palette pair: '%s' could not be moved to the Recycle Bin", path.c_str());
		return false;
	}

	if (!PaletteFile::Save(path, content))
	{
		LOG("palette pair: '%s' could not be written", path.c_str());
		return false;
	}

	outTitle = content.info.name;
	PaletteChoice::RefreshPartner(chara, file.c_str());
	return true;
}

}

bool PalettePair::IsCompanion(int chara, const char* file)
{
	const bool pairs = Characters::PartnerOf(chara) >= 0 || Characters::MainOf(chara) >= 0;
	return pairs && PaletteFile::IsCompanion(file);
}

bool PalettePair::HasCompanion(int chara, const char* file)
{
	if (Characters::PartnerOf(chara) < 0 || file == nullptr || file[0] == '\0')
		return false;

	return FileExists(CompanionPath(chara, file));
}

bool PalettePair::AttachFile(int chara, const std::string& file, const std::string& partnerFile, std::string& outTitle)
{
	const int partner = Characters::PartnerOf(chara);
	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (partner < 0 || !PaletteFile::Load(PaletteLibrary::PathOf(partner, partnerFile.c_str()), *content))
		return false;

	return Attach(chara, file, *content, outTitle);
}

bool PalettePair::AttachOriginal(int chara, const std::string& file, std::string& outTitle)
{
	const int partner = Characters::PartnerOf(chara);
	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (partner < 0 || !ComposeOriginal(partner, 0, content->pages[0]))
		return false;

	content->subMask = 1;
	strncpy_s(content->info.name, kOriginalTitle, _TRUNCATE);

	return Attach(chara, file, *content, outTitle);
}

bool PalettePair::KeepWorn(int seat, const std::string& file, const PaletteFile::Info& mainInfo)
{
	const int partnerSeat = PaletteOwner::PartnerSeat(seat);

	if (partnerSeat < 0 || !PalettePaint::IsStaged(partnerSeat))
		return true;

	const int partner = PaletteOwner::CharaNumber(partnerSeat);
	const std::string worn = PaletteChoice::WornFile(partnerSeat);
	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	const bool hasOwnInfo = !worn.empty() &&
		PaletteFile::Load(PaletteLibrary::PathOf(partner, worn.c_str()), *content);
	const PaletteFile::Info info = hasOwnInfo ? content->info : mainInfo;

	*content = {};
	content->info = info;

	for (int sub = 0; sub < PaletteFile::kSubPalettes; ++sub)
	{
		const uint8_t* const page = PalettePaint::GetStaged(partnerSeat, sub);

		if (page == nullptr)
			continue;

		std::memcpy(content->pages[sub], page, PaletteFile::kBytes);
		content->subMask |= static_cast<uint8_t>(1u << sub);
	}

	if ((content->subMask & 1u) == 0 && !ComposeOriginal(partner, 0, content->pages[0]))
		return false;

	content->subMask |= 1u;
	content->hasEffects = EffectPaint::GetEditedCount(partnerSeat) > 0;

	if (content->hasEffects)
		EffectPaint::GetBlock(partnerSeat, content->effects);

	if (!PaletteFile::Save(CompanionPath(PaletteOwner::CharaNumber(seat), file), *content))
		return false;

	PaletteChoice::Forget(partner);
	PaletteChoice::NoteWorn(partnerSeat, PaletteFile::CompanionOf(file).c_str());
	return true;
}
