#include "Addons/GekkoNetPackage.h"

#include "Addons/AddonApi.h"
#include "Addons/AddonManifest.h"
#include "Core/TextList.h"
#include "Core/ZipArchive.h"

#include <Windows.h>

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

constexpr const char* kManifestName = "addon.ini";
constexpr const char* kNewSuffix = ".new";
constexpr const char* kReplacedSuffix = ".old";
constexpr int kNotFound = -1;

using Bytes = std::vector<uint8_t>;

size_t LeafAt(const std::string& name)
{
	const size_t slash = name.find_last_of("/\\");
	return slash == std::string::npos ? 0 : slash + 1;
}

int FindManifest(const ZipArchive::Source& zip)
{
	for (int i = 0; i < zip.Count(); ++i)
	{
		const std::string& name = zip.Name(i);

		if (TextList::SameNoCase(name.substr(LeafAt(name)), kManifestName))
			return i;
	}

	return kNotFound;
}

int FindSibling(const ZipArchive::Source& zip, int manifest, const std::string& leaf)
{
	const std::string& name = zip.Name(manifest);
	const std::string wanted = name.substr(0, LeafAt(name)) + leaf;

	for (int i = 0; i < zip.Count(); ++i)
	{
		if (TextList::SameNoCase(zip.Name(i), wanted))
			return i;
	}

	return kNotFound;
}

bool IsPlainFileName(const std::string& name)
{
	return !name.empty() && name.find_first_of("/\\:") == std::string::npos && ZipArchive::IsSafePath(name);
}

bool IsLibrary(const Bytes& data)
{
	return data.size() > 2 && data[0] == 'M' && data[1] == 'Z';
}

bool WriteFileTo(const std::string& path, const Bytes& data)
{
	FILE* file = nullptr;

	if (fopen_s(&file, path.c_str(), "wb") != 0 || file == nullptr)
		return false;

	const bool written = fwrite(data.data(), 1, data.size(), file) == data.size();
	return fclose(file) == 0 && written;
}

bool MoveOver(const std::string& from, const std::string& to)
{
	return MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// Windows does not let a loaded DLL be overwritten or deleted, but it can be renamed.
bool Replace(const std::string& path, const Bytes& data)
{
	const std::string fresh = path + kNewSuffix;
	const std::string replaced = path + kReplacedSuffix;

	if (!WriteFileTo(fresh, data))
	{
		DeleteFileA(fresh.c_str());
		return false;
	}

	const bool hadOne = GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;

	if ((!hadOne || MoveOver(path, replaced)) && MoveOver(fresh, path))
		return true;

	if (hadOne && GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		MoveOver(replaced, path);

	DeleteFileA(fresh.c_str());
	return false;
}

bool Refuse(std::string& outError, const char* reason)
{
	outError = reason;
	return false;
}

}

bool GekkoNetPackage::Install(const std::string& archive, const std::string& folder, std::string& outError)
{
	outError.clear();

	ZipArchive::Source zip;

	if (!zip.Open(archive))
		return Refuse(outError, "the download is not a zip file");

	const int manifestAt = FindManifest(zip);
	Bytes manifestBytes;

	if (manifestAt == kNotFound || !zip.Read(manifestAt, manifestBytes))
		return Refuse(outError, "the download has no addon.ini");

	const AddonManifest manifest =
		AddonManifest::Parse(std::string(manifestBytes.begin(), manifestBytes.end()), std::string());

	if (!TextList::SameNoCase(manifest.id, kId))
		return Refuse(outError, "the download is another add-on");

	if (!manifest.Supports(UNI2_GAME_ID_MBTL))
		return Refuse(outError, "this version does not support MELTY BLOOD: TYPE LUMINA");

	const int libraryAt = IsPlainFileName(manifest.nativeDll) ? FindSibling(zip, manifestAt, manifest.nativeDll) : kNotFound;
	Bytes library;

	if (libraryAt == kNotFound || !zip.Read(libraryAt, library) || !IsLibrary(library))
		return Refuse(outError, "the download has no add-on DLL");

	const std::string root = folder + "\\";
	ZipArchive::MakeFolders(root);

	if (Replace(root + manifest.nativeDll, library) && Replace(root + kManifestName, manifestBytes))
		return true;

	return Refuse(outError, "the add-on folder could not be written");
}

void GekkoNetPackage::RemoveReplaced(const std::string& folder)
{
	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((folder + "\\*" + kReplacedSuffix).c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return;

	do
	{
		DeleteFileA((folder + "\\" + found.cFileName).c_str());
	} while (FindNextFileA(search, &found));

	FindClose(search);
}
