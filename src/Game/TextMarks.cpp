#include "Game/TextMarks.h"

#include <cctype>

namespace {

constexpr char kOpen = '\\';
constexpr char kMark = '@';

bool EndsInLetter(const char* begin, const char* end)
{
	return end != begin && std::isalpha(static_cast<unsigned char>(end[-1])) != 0;
}

}

void TextMarks::DropButtonMarks(char* text)
{
	char* out = text;
	bool isButton = false;

	for (const char* in = text; *in != '\0'; ++in)
	{
		if (in[0] == kOpen && in[1] == kMark)
		{
			if (EndsInLetter(text, out))
				*out++ = ' ';

			isButton = true;
			++in;
			continue;
		}

		if (isButton && *in == kMark)
		{
			isButton = false;
			continue;
		}

		*out++ = *in;
	}

	*out = '\0';
}
