#include "Game/Menus/RowMarks.h"

#include <cstdio>
#include <cstring>

namespace {

constexpr char kChecked[] = "[x] ";
constexpr char kUnchecked[] = "[ ] ";
constexpr size_t kCheckLength = sizeof(kChecked) - 1;

static_assert(sizeof(kChecked) == sizeof(kUnchecked), "both checks take the same room");

bool StartsWith(const char* word, const char* mark)
{
	return std::strncmp(word, mark, kCheckLength) == 0;
}

}

void RowMarks::Format(const char* label, char* out, size_t size) const
{
	sprintf_s(out, size, "%s%s %c%2dF%c", checked ? kChecked : kUnchecked, label,
		editing ? '[' : '(', delay, editing ? ']' : ')');
}

RowMarks::Texts RowMarks::Strip(char* word)
{
	Texts texts;
	texts.checked = StartsWith(word, kChecked);

	if (texts.checked || StartsWith(word, kUnchecked))
		std::memmove(word, word + kCheckLength, std::strlen(word + kCheckLength) + 1);

	char* const closed = std::strrchr(word, '(');
	char* const open = std::strrchr(word, '[');
	char* const start = open > closed ? open : closed;
	if (start == nullptr || start == word || start[-1] != ' ')
		return texts;

	strncpy_s(texts.delay, start, _TRUNCATE);
	start[-1] = '\0';
	return texts;
}
