#include "Game/LocalizedFiles.h"

namespace {

constexpr const char* kLanguagePrefix = "___";
constexpr size_t kLanguagePrefixLength = 3;

size_t RootLength(const std::string& key)
{
	if (key.compare(0, kLanguagePrefixLength, kLanguagePrefix) != 0)
		return 0;

	const size_t separator = key.find('\\');
	return separator == std::string::npos ? 0 : separator + 1;
}

}

void LocalizedFiles::AddLayer(const FileIndex& layer)
{
	for (const FileIndex::Map::value_type& entry : layer.Entries())
	{
		m_files.Add(entry.first, entry.second);
		m_languages.erase(entry.first);
	}

	for (const FileIndex::Map::value_type& entry : layer.Entries())
	{
		const size_t root = RootLength(entry.first);

		if (root != 0)
			m_languages[entry.first.substr(root)][entry.first.substr(0, root)] = entry.second;
	}
}

const std::string* LocalizedFiles::Find(const std::string& key, const std::vector<std::string>& roots) const
{
	const auto languages = m_languages.find(key);

	if (languages == m_languages.end())
		return m_files.Find(key);

	for (const std::string& root : roots)
	{
		const auto found = languages->second.find(root);

		if (found != languages->second.end())
			return &found->second;
	}

	return m_files.Find(key);
}

bool LocalizedFiles::HasLanguages() const
{
	return !m_languages.empty();
}

const FileIndex::Map& LocalizedFiles::Entries() const
{
	return m_files.Entries();
}

int LocalizedFiles::Count() const
{
	return m_files.Count();
}

void LocalizedFiles::Swap(LocalizedFiles& other)
{
	m_files.Swap(other.m_files);
	m_languages.swap(other.m_languages);
}
