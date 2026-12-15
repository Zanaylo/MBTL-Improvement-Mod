#pragma once

#include "Replay/ReplayFile.h"

#include <string>
#include <vector>

namespace ReplayFiles
{
	void Install();

	bool SavesEach();
	void SetSavesEach(bool enabled);

	std::string Folder();
	const std::vector<std::string>& List();
	int Revision();
	void Refresh();

	bool ReadInfo(const std::string& file, ReplayFile::Info& out);
	std::string PlayerName(const ReplayFile::Info& info, int side);

	bool HasGameFolder();
	void ExportAll();
	bool AddToGameList(const std::string& file, std::string& error);
	bool Watch(const std::string& file, std::string& error);

	std::string GameListText();
	const std::string& StatusText();
}
