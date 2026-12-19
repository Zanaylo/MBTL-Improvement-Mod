#include "Core/ConfigFiles.h"

#include "Core/ConfigSplit.h"
#include "Core/IniDocument.h"
#include "Core/TextFile.h"

#include <Windows.h>

namespace {

constexpr char kMainFile[] = "Config\\Mod.ini";
constexpr char kBackupSuffix[] = ".bak";
constexpr char kEquals = '=';
constexpr int kMostBackups = 100;

using ConfigFiles::Outcome;
using ConfigFiles::Result;

bool Exists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool WriteMainLast(const std::string& root, const std::map<std::string, std::string>& files)
{
	for (const auto& file : files)
	{
		if (file.first != kMainFile && !TextFile::WriteReplacing(root + file.first, file.second))
			return false;
	}

	const auto main = files.find(kMainFile);
	return main == files.end() || TextFile::WriteReplacing(root + kMainFile, main->second);
}

std::string FreeBackupName(const std::string& legacyPath)
{
	const std::string first = legacyPath + kBackupSuffix;

	if (!Exists(first))
		return first;

	for (int number = 2; number <= kMostBackups; ++number)
	{
		const std::string candidate = first + std::to_string(number);

		if (!Exists(candidate))
			return candidate;
	}

	return std::string();
}

std::string BackUp(const std::string& legacyPath)
{
	const std::string backup = FreeBackupName(legacyPath);

	if (backup.empty() || !MoveFileExA(legacyPath.c_str(), backup.c_str(), 0))
		return std::string();

	return backup;
}

bool IsShippedDefault(const IniDocument& defaults, const std::string& section, const std::string& key,
	const std::string& value)
{
	std::string shipped;
	return defaults.Find(section, key, shipped) && shipped == value;
}

void SetEntry(IniDocument& into, const IniDocument& defaults, const std::string& section, const std::string& line)
{
	const size_t equals = line.find(kEquals);

	if (equals == std::string::npos)
		return;

	const std::string key = line.substr(0, equals);
	const std::string value = line.substr(equals + 1);

	if (IsShippedDefault(defaults, section, key, value))
		return;

	into.Set(section, key, value);
}

std::string MergedText(const std::string& existing, const std::string& incoming, const IniDocument& defaults)
{
	IniDocument merged = IniDocument::Parse(existing);
	const IniDocument added = IniDocument::Parse(incoming);

	for (const std::string& section : added.SectionNames())
	{
		for (const std::string& line : added.Section(section))
			SetEntry(merged, defaults, section, line);
	}

	return merged.Text();
}

Result Merge(const std::string& root, const std::string& legacyPath, const std::string& defaultsText)
{
	const IniDocument defaults = IniDocument::Parse(defaultsText);
	const IniDocument dropped = IniDocument::Parse(TextFile::ReadAll(legacyPath));
	std::map<std::string, std::string> files = ConfigSplit::Split(dropped);

	for (auto& file : files)
		file.second = MergedText(TextFile::ReadAll(root + file.first), file.second, defaults);

	if (!WriteMainLast(root, files))
		return { Outcome::Failed, 0, std::string() };

	const std::string backup = BackUp(legacyPath);
	const Outcome kind = backup.empty() ? Outcome::Failed : Outcome::Merged;
	return { kind, static_cast<int>(files.size()), backup };
}

Result SplitFirstTime(const std::string& root, const std::string& legacyPath, const std::string& defaults)
{
	const bool migrating = Exists(legacyPath);
	const IniDocument document = IniDocument::Parse(migrating ? TextFile::ReadAll(legacyPath) : defaults);
	const std::map<std::string, std::string> files = ConfigSplit::Split(document);

	if (!WriteMainLast(root, files))
		return { Outcome::Failed, 0, std::string() };

	if (!migrating)
		return { Outcome::Fresh, static_cast<int>(files.size()), std::string() };

	const std::string backup = BackUp(legacyPath);
	const Outcome kind = backup.empty() ? Outcome::Failed : Outcome::Migrated;
	return { kind, static_cast<int>(files.size()), backup };
}

}

ConfigFiles::Result ConfigFiles::PrepareIn(const std::string& root, const std::string& legacyPath,
	const std::string& defaults)
{
	const bool split = Exists(root + kMainFile);
	const bool dropped = Exists(legacyPath);

	if (split && !dropped)
		return { Outcome::Ready, 0, std::string() };

	if (split)
		return Merge(root, legacyPath, defaults);

	return SplitFirstTime(root, legacyPath, defaults);
}
