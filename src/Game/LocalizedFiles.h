#pragma once

#include "Core/FileIndex.h"

#include <string>
#include <unordered_map>
#include <vector>

class LocalizedFiles
{
public:
	void AddLayer(const FileIndex& layer);

	const std::string* Find(const std::string& key, const std::vector<std::string>& roots) const;
	bool HasLanguages() const;

	const FileIndex::Map& Entries() const;
	int Count() const;

	void Swap(LocalizedFiles& other);

private:
	using ByRoot = std::unordered_map<std::string, std::string>;

	FileIndex m_files;
	std::unordered_map<std::string, ByRoot> m_languages;
};
