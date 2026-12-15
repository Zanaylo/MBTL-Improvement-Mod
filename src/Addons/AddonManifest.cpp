#include "Addons/AddonManifest.h"

#include "Core/TextList.h"

#include <algorithm>

namespace {

constexpr const char* kGameSeparators = ",;| ";
constexpr const char* kDefaultGame = "uni2";

bool IsValidAddonId(const std::string& id)
{
	if (id.empty() || id.size() > 64 || id == "." || id == "..")
		return false;

	for (const char c : id)
	{
		const unsigned char u = static_cast<unsigned char>(c);

		if (u <= 0x20 || u >= 0x7f || c == '|' || c == '[' || c == ']' || c == '/' || c == '\\' || c == ':')
			return false;
	}

	return true;
}

}

AddonManifest AddonManifest::Parse(const std::string& text, const std::string& fallbackId)
{
	AddonManifest manifest;
	manifest.id = fallbackId;
	manifest.name = fallbackId;

	bool inSection = true;
	size_t cursor = 0;

	while (cursor < text.size())
	{
		const size_t end = text.find('\n', cursor);
		const std::string raw = end == std::string::npos ? text.substr(cursor) : text.substr(cursor, end - cursor);
		cursor = end == std::string::npos ? text.size() : end + 1;

		const std::string line = TextList::Trimmed(raw);

		if (line.empty() || line[0] == ';' || line[0] == '#')
			continue;

		if (line.front() == '[' && line.back() == ']')
		{
			const std::string section = TextList::Trimmed(line.substr(1, line.size() - 2));
			inSection = TextList::SameNoCase(section, "Addon");
			continue;
		}

		if (!inSection)
			continue;

		const size_t eq = line.find('=');

		if (eq == std::string::npos)
			continue;

		const std::string key = TextList::Trimmed(line.substr(0, eq));
		const std::string value = TextList::Trimmed(line.substr(eq + 1));

		if (TextList::SameNoCase(key, "Id") && IsValidAddonId(value))
			manifest.id = value;
		else if (TextList::SameNoCase(key, "Name") && !value.empty())
			manifest.name = value;
		else if (TextList::SameNoCase(key, "Version"))
			manifest.version = value;
		else if (TextList::SameNoCase(key, "Author"))
			manifest.author = value;
		else if (TextList::SameNoCase(key, "Description") || TextList::SameNoCase(key, "Note"))
			manifest.description = value;
		else if (TextList::SameNoCase(key, "Native") || TextList::SameNoCase(key, "Dll"))
			manifest.nativeDll = value;
		else if (TextList::SameNoCase(key, "Url"))
			manifest.url = value;
		else if (TextList::SameNoCase(key, "Games"))
			manifest.games = TextList::Split(value, kGameSeparators);
	}

	manifest.settings = AddonSettings::Parse(text);

	if (manifest.games.empty())
		manifest.games.push_back(kDefaultGame);

	return manifest;
}

bool AddonManifest::Supports(const std::string& game) const
{
	return std::any_of(games.begin(), games.end(),
		[&game](const std::string& item) { return TextList::SameNoCase(item, game); });
}
