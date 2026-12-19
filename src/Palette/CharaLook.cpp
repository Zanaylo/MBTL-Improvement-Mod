#include "Palette/CharaLook.h"

#include <cstring>

namespace {

constexpr char kSeparator = '|';

}

bool CharaLook::IsStock(const Look& look)
{
	return look.files[0].empty() && look.files[1].empty();
}

bool CharaLook::Same(const Look& a, const Look& b)
{
	return _stricmp(a.files[0].c_str(), b.files[0].c_str()) == 0 &&
		_stricmp(a.files[1].c_str(), b.files[1].c_str()) == 0;
}

std::string CharaLook::ToText(const Look& look)
{
	return look.files[0] + kSeparator + look.files[1];
}

bool CharaLook::FromText(const std::string& text, Look& out)
{
	const size_t separator = text.find(kSeparator);

	if (separator == std::string::npos)
		return false;

	out.files[0] = text.substr(0, separator);
	out.files[1] = text.substr(separator + 1);
	return true;
}
