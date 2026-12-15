#include "Hooks/BytePattern.h"

#include <cstdlib>
#include <cstring>

namespace {

constexpr int kAnyByte = -1;

std::vector<int> Parse(const char* pattern)
{
	std::vector<int> bytes;

	for (const char* cursor = pattern; *cursor != '\0';)
	{
		if (*cursor == ' ')
		{
			++cursor;
			continue;
		}

		bytes.push_back(*cursor == '?' ? kAnyByte : static_cast<int>(std::strtoul(cursor, nullptr, 16)));

		while (*cursor != ' ' && *cursor != '\0')
			++cursor;
	}

	return bytes;
}

bool Matches(const uint8_t* at, const std::vector<int>& bytes)
{
	for (size_t i = 0; i < bytes.size(); ++i)
	{
		if (bytes[i] != kAnyByte && at[i] != bytes[i])
			return false;
	}

	return true;
}

}

std::vector<uint8_t*> BytePattern::FindAll(ImageSection where, const char* pattern)
{
	std::vector<uint8_t*> hits;
	const std::vector<int> bytes = Parse(pattern);

	if (where.begin == nullptr || bytes.empty() || bytes.front() == kAnyByte || where.size < bytes.size())
		return hits;

	const uint8_t* const last = where.begin + where.size - bytes.size();

	for (uint8_t* cursor = where.begin; cursor <= last; ++cursor)
	{
		cursor = static_cast<uint8_t*>(std::memchr(cursor, bytes.front(), static_cast<size_t>(last - cursor) + 1));

		if (cursor == nullptr)
			break;

		if (Matches(cursor, bytes))
			hits.push_back(cursor);
	}

	return hits;
}

uint8_t* BytePattern::FindOnly(ImageSection where, const char* pattern)
{
	const std::vector<uint8_t*> hits = FindAll(where, pattern);
	return hits.size() == 1 ? hits.front() : nullptr;
}
