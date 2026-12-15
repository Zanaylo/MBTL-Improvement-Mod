#pragma once

#include "Game/FileOverlay.h"
#include "Game/FileSource.h"

#include <string>

namespace ModFiles
{
	bool Initialize();

	void AddOverlay(IFileOverlay* overlay);
	void AddSource(IFileSource* source);
	bool Find(const char* gamePath, std::string& out);
	void Rescan();
	void OnFrame();

	int Count();
	int OwnCount();
	int Served();

	const char* Root();
	const char* StatusText();
}
