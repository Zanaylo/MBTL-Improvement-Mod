#include "Core/LogLevelRule.h"

#include <cctype>
#include <cstring>

namespace {

bool ContainsWordIgnoreCase(const char* text, const char* needle)
{
	const size_t len = std::strlen(needle);

	for (const char* p = text; *p != '\0'; ++p)
	{
		if (p != text && std::isalpha(static_cast<unsigned char>(p[-1])))
			continue;

		size_t i = 0;

		while (i < len && std::tolower(static_cast<unsigned char>(p[i])) == needle[i])
			++i;

		if (i == len)
			return true;
	}

	return false;
}

}

LogLevel LogLevelRule::Classify(const char* text)
{
	if (ContainsWordIgnoreCase(text, "fault") || ContainsWordIgnoreCase(text, "error") ||
		ContainsWordIgnoreCase(text, "failed"))
	{
		return LogLevel::Error;
	}

	if (ContainsWordIgnoreCase(text, "warn") || ContainsWordIgnoreCase(text, "could not") ||
		ContainsWordIgnoreCase(text, "unavailable") || ContainsWordIgnoreCase(text, "missing"))
	{
		return LogLevel::Warn;
	}

	return LogLevel::Info;
}
