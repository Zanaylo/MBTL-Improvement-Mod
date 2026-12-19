#include "Palette/ImportedName.h"

namespace {

std::string StemOf(const std::string& path)
{
	const size_t slash = path.find_last_of("\\/");
	const std::string file = path.substr(slash == std::string::npos ? 0 : slash + 1);
	return file.substr(0, file.find_last_of('.'));
}

}

std::string ImportedName::After(int sub, const std::string& currentName, const std::string& pngPath)
{
	if (sub != 0 && !currentName.empty())
		return currentName;

	return StemOf(pngPath);
}
