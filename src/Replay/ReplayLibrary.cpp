#include "Replay/ReplayLibrary.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Replay/ReplayFileNames.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace {

constexpr int kSavesPerSweep = 8;
constexpr int kMaxWaits = 10;

std::vector<std::string> ReplaysIn(const std::string& folder)
{
	std::vector<std::string> files;
	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((folder + "*" + ReplayFileNames::kExtension).c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return files;

	do
	{
		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			files.push_back(found.cFileName);
	}
	while (FindNextFileA(search, &found));

	FindClose(search);
	return files;
}

uint64_t LastWriteOf(const std::string& folder)
{
	WIN32_FILE_ATTRIBUTE_DATA data = {};

	if (folder.empty() || !GetFileAttributesExA(folder.c_str(), GetFileExInfoStandard, &data))
		return 0;

	return (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
}

bool ReadHead(const std::string& path, std::vector<uint8_t>& out)
{
	FILE* file = nullptr;

	if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
		return false;

	out.resize(ReplayFile::kHeaderBytes);
	const size_t read = fread(out.data(), 1, out.size(), file);
	fclose(file);

	return read == out.size();
}

}

ReplayLibrary::ReplayLibrary(std::string folder, NameSource names)
	: m_folder(std::move(folder)), m_names(std::move(names))
{
}

void ReplayLibrary::SetGameFolder(const std::string& folder)
{
	if (m_gameFolder == folder)
		return;

	m_gameFolder = folder;
	m_gameFolderTime = 0;
	m_backlog = false;
	m_waited = 0;
}

ReplayLibrary::SaveResult ReplayLibrary::Save(const std::string& nativeFile, bool needsNames)
{
	std::vector<uint8_t> file;
	ReplayFile::Info info;

	if (!ReadWholeFile(m_gameFolder + nativeFile, file) || !ReplayFile::IsWhole(file) || !ReplayFile::ReadHeader(file, info))
		return SaveResult::Unreadable;

	if (ReplayFileNames::HasStamp(Files(), info.time))
		return SaveResult::AlreadyThere;

	std::string names[ReplayFile::kPlayers];

	for (int side = 0; side < ReplayFile::kPlayers; ++side)
	{
		const uint64_t id = info.players[side].steamId;
		names[side] = id != 0 ? m_names(id) : std::string();

		if (needsNames && id != 0 && names[side].empty())
			return SaveResult::NotReady;
	}

	const std::string name = ReplayFileNames::Compose(info, names, ReplayFileNames::NextNumber(Files(), info.time));

	if (!CreateDirectoryTree(m_folder) || !WriteWholeFile(m_folder + name, file))
	{
		LOG("ReplayLibrary: %s could not be written", name.c_str());
		return SaveResult::CannotWrite;
	}

	LOG("ReplayLibrary: saved %s as %s", nativeFile.c_str(), name.c_str());
	m_files.insert(std::upper_bound(m_files.begin(), m_files.end(), name, std::greater<std::string>()), name);
	++m_revision;
	return SaveResult::Saved;
}

bool ReplayLibrary::ShouldWait(SaveResult result)
{
	if (result == SaveResult::Saved || result == SaveResult::AlreadyThere || ++m_waited > kMaxWaits)
	{
		m_waited = 0;
		return false;
	}

	return true;
}

ReplayLibrary::SweepResult ReplayLibrary::Sweep(bool save)
{
	const uint64_t changed = LastWriteOf(m_gameFolder);

	if (changed == 0 || (changed == m_gameFolderTime && !m_backlog))
		return SweepResult::Idle;

	m_gameFolderTime = changed;
	m_backlog = true;

	const std::vector<std::string> pending = ReplayFileNames::NativeNewerThan(ReplaysIn(m_gameFolder), m_lastHandled);

	if (!save)
	{
		if (!pending.empty())
			m_lastHandled = pending.back();

		m_backlog = false;
		return SweepResult::Done;
	}

	int saved = 0;

	for (const std::string& file : pending)
	{
		if (saved == kSavesPerSweep)
			return SweepResult::MoreToDo;

		const bool isNewest = &file == &pending.back();
		const bool namesCanWait = isNewest && m_waited < kMaxWaits;

		if (ShouldWait(Save(file, namesCanWait)))
			return SweepResult::Waiting;

		m_lastHandled = file;
		++saved;
	}

	m_backlog = false;
	return SweepResult::Done;
}

int ReplayLibrary::ExportAll()
{
	Refresh();
	int saved = 0;

	for (const std::string& file : ReplayFileNames::NativeNewerThan(ReplaysIn(m_gameFolder), std::string()))
		saved += Save(file, false) == SaveResult::Saved ? 1 : 0;

	return saved;
}

bool ReplayLibrary::AddToGameList(const std::string& file, std::string& error)
{
	error.clear();

	std::vector<uint8_t> bytes;
	ReplayFile::Info info;

	if (LastWriteOf(m_gameFolder) == 0)
		error = "the game's replay folder was not found";
	else if (!ReadWholeFile(m_folder + file, bytes) || !ReplayFile::IsWhole(bytes) || !ReplayFile::ReadHeader(bytes, info))
		error = "that file is not a replay this game can read";

	if (!error.empty())
		return false;

	const std::string target = m_gameFolder + ReplayFileNames::NativeName(info.time);

	if (GetFileAttributesA(target.c_str()) != INVALID_FILE_ATTRIBUTES)
		error = "that replay is already in the game's list";
	else if (CountInGameList() >= kGameListCapacity)
		error = "the game's list is full (400), so it would delete a replay. Use Watch instead";
	else if (!WriteWholeFile(target, bytes))
		error = "the file could not be written";

	return error.empty();
}

bool ReplayLibrary::ReadInfo(const std::string& file, ReplayFile::Info& out) const
{
	std::vector<uint8_t> head;
	return ReadHead(m_folder + file, head) && ReplayFile::ReadHeader(head, out);
}

int ReplayLibrary::CountInGameList() const
{
	return static_cast<int>(ReplaysIn(m_gameFolder).size());
}

const std::vector<std::string>& ReplayLibrary::Files()
{
	if (m_filesRead)
		return m_files;

	m_files = ReplaysIn(m_folder);
	std::sort(m_files.begin(), m_files.end(), std::greater<std::string>());
	m_filesRead = true;
	return m_files;
}

void ReplayLibrary::Refresh()
{
	m_filesRead = false;
	++m_revision;
}
