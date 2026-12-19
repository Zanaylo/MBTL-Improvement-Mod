#include "Network/PaletteHub/PaletteHubFiles.h"

#include "Core/utils.h"
#include "Palette/PaletteFile.h"

#include <Windows.h>

#include <cstring>
#include <memory>

namespace {

constexpr const char* kForbidden = "<>:\"/\\|?*";
constexpr const char* kFallbackName = "Online palette";
constexpr const char* kTrimmed = " .";
constexpr int kMaxCopies = 999;
constexpr size_t kMaxStemLength = 64;

bool IsReservedDeviceName(const std::string& name)
{
	const size_t dot = name.find('.');
	std::string stem = dot == std::string::npos ? name : name.substr(0, dot);

	while (!stem.empty() && stem.back() == ' ')
		stem.pop_back();

	static const char* const kReserved[] = {
		"CON", "PRN", "AUX", "NUL",
		"COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
		"LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
	};

	for (const char* reserved : kReserved)
	{
		if (_stricmp(stem.c_str(), reserved) == 0)
			return true;
	}

	return false;
}

std::string Clean(const std::string& name)
{
	std::string out;

	for (const char raw : name)
	{
		const unsigned char c = static_cast<unsigned char>(raw);
		out.push_back(c < 0x20 || c == 0x7f || strchr(kForbidden, raw) != nullptr ? '_' : raw);
	}

	const size_t first = out.find_first_not_of(kTrimmed);

	if (first == std::string::npos)
		return kFallbackName;

	const size_t last = out.find_last_not_of(kTrimmed);
	std::string stem = out.substr(first, last - first + 1);

	if (stem.size() > kMaxStemLength)
	{
		stem.resize(kMaxStemLength);
		const size_t trimmedEnd = stem.find_last_not_of(kTrimmed);
		stem = trimmedEnd == std::string::npos ? kFallbackName : stem.substr(0, trimmedEnd + 1);
	}

	if (IsReservedDeviceName(stem))
		stem += "_";

	return stem;
}

std::string AwayFromCompanionSuffix(const std::string& stem)
{
	return PaletteFile::IsCompanion((stem + PaletteFile::kExtension).c_str()) ? stem + "_" : stem;
}

bool IsMainPalette(const std::string& file)
{
	const size_t extension = strlen(PaletteFile::kExtension);

	return file.size() > extension && _stricmp(file.c_str() + file.size() - extension, PaletteFile::kExtension) == 0 &&
		!PaletteFile::IsCompanion(file.c_str());
}

bool FileExists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

enum class CompanionState
{
	Same,
	Missing,
	Different,
};

CompanionState CompareCompanion(const std::string& path, const std::vector<uint8_t>& wanted)
{
	if (wanted.empty())
		return CompanionState::Same;

	std::vector<uint8_t> bytes;

	if (!FileExists(path))
		return CompanionState::Missing;

	return ReadWholeFile(path, bytes) && bytes == wanted ? CompanionState::Same : CompanionState::Different;
}

}

std::string PaletteHubFiles::FileNameFor(const std::string& paletteName, const Exists& exists)
{
	const std::string stem = AwayFromCompanionSuffix(Clean(paletteName));
	const std::string first = stem + PaletteFile::kExtension;

	if (!exists(first))
		return first;

	for (int copy = 2; copy <= kMaxCopies; ++copy)
	{
		const std::string candidate = stem + " (" + std::to_string(copy) + ")" + PaletteFile::kExtension;

		if (!exists(candidate))
			return candidate;
	}

	return stem + " (" + std::to_string(kMaxCopies + 1) + ")" + PaletteFile::kExtension;
}

PaletteHubFiles::LocalCopies::Shelf& PaletteHubFiles::LocalCopies::ShelfOf(const std::string& folder)
{
	const auto found = m_folders.find(folder);

	if (found != m_folders.end())
		return found->second;

	Shelf& shelf = m_folders[folder];

	for (const std::string& name : ListFileNames(folder))
	{
		std::vector<uint8_t> bytes;

		if (IsMainPalette(name) && ReadWholeFile(folder + "\\" + name, bytes))
			shelf.emplace_back(name, std::move(bytes));
	}

	return shelf;
}

std::vector<std::string> PaletteHubFiles::LocalCopies::Find(const std::string& folder,
	const std::vector<uint8_t>& file)
{
	std::vector<std::string> names;

	for (const auto& [name, bytes] : ShelfOf(folder))
	{
		if (bytes == file)
			names.push_back(name);
	}

	return names;
}

void PaletteHubFiles::LocalCopies::Add(const std::string& folder, const std::string& name,
	const std::vector<uint8_t>& file)
{
	ShelfOf(folder).emplace_back(name, file);
}

bool PaletteHubFiles::ReadUpload(const std::string& path, bool paired, PaletteHubProtocol::Upload& out)
{
	out.companion.clear();

	if (!ReadWholeFile(path, out.file))
		return false;

	return !paired || ReadWholeFile(PaletteFile::CompanionOf(path), out.companion);
}

PaletteHubFiles::SaveResult PaletteHubFiles::Save(const std::string& folder, const PaletteHubProtocol::Item& item,
	LocalCopies& copies, std::string& outFile)
{
	for (const std::string& name : copies.Find(folder, item.file))
	{
		const std::string companion = folder + "\\" + PaletteFile::CompanionOf(name);
		const CompanionState state = CompareCompanion(companion, item.companion);

		if (state == CompanionState::Different)
			continue;

		outFile = name;

		if (state == CompanionState::Same)
			return SaveResult::AlreadyHave;

		return WriteWholeFile(companion, item.companion) ? SaveResult::Saved : SaveResult::Failed;
	}

	CreateDirectoryTree(folder);

	outFile = FileNameFor(item.name, [&folder, &item](const std::string& name)
	{
		return FileExists(folder + "\\" + name) ||
			(!item.companion.empty() && FileExists(folder + "\\" + PaletteFile::CompanionOf(name)));
	});

	const std::string path = folder + "\\" + outFile;

	if (!WriteWholeFile(path, item.file))
		return SaveResult::Failed;

	if (!item.companion.empty() && !WriteWholeFile(PaletteFile::CompanionOf(path), item.companion))
	{
		DeleteFileA(path.c_str());
		return SaveResult::Failed;
	}

	copies.Add(folder, outFile, item.file);
	return SaveResult::Saved;
}

PaletteHubFiles::SaveResult PaletteHubFiles::SaveTwin(const std::string& folder, const PaletteHubProtocol::Item& item,
	LocalCopies& copies, std::string& outFile)
{
	const std::unique_ptr<PaletteFile::Content> content = std::make_unique<PaletteFile::Content>();

	if (!PaletteFile::Parse(item.twin, *content))
		return SaveResult::Failed;

	PaletteHubProtocol::Item twin;
	twin.name = content->info.name[0] != '\0' ? content->info.name : item.name;
	twin.file = item.twin;

	return Save(folder, twin, copies, outFile);
}
