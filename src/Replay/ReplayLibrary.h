#pragma once

#include "Replay/ReplayFile.h"

#include <functional>
#include <string>
#include <vector>

class ReplayLibrary
{
public:
	static constexpr int kGameListCapacity = 400;

	using NameSource = std::function<std::string(uint64_t)>;

	enum class SweepResult
	{
		Idle,
		Waiting,
		MoreToDo,
		Done,
	};

	ReplayLibrary(std::string folder, NameSource names);

	void SetGameFolder(const std::string& folder);
	const std::string& GameFolder() const { return m_gameFolder; }
	const std::string& Folder() const { return m_folder; }

	void SetLastHandled(const std::string& file) { m_lastHandled = file; }
	const std::string& LastHandled() const { return m_lastHandled; }

	SweepResult Sweep(bool save);
	int ExportAll();
	bool AddToGameList(const std::string& file, std::string& error);

	bool ReadInfo(const std::string& file, ReplayFile::Info& out) const;
	int CountInGameList() const;

	const std::vector<std::string>& Files();
	int Revision() const { return m_revision; }
	void Refresh();

private:
	enum class SaveResult
	{
		Saved,
		AlreadyThere,
		NotReady,
		Unreadable,
		CannotWrite,
	};

	SaveResult Save(const std::string& nativeFile, bool needsNames);
	bool ShouldWait(SaveResult result);

	std::string m_folder;
	std::string m_gameFolder;
	NameSource m_names;
	std::string m_lastHandled;

	std::vector<std::string> m_files;
	bool m_filesRead = false;
	int m_revision = 0;

	uint64_t m_gameFolderTime = 0;
	bool m_backlog = false;
	int m_waited = 0;
};
