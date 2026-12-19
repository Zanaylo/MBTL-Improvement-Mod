#include "Web/UpdateInstall.h"

#include "Core/Json.h"
#include "Core/ZipArchive.h"
#include "Core/info.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/DeviceListener.h"
#include "Web/Http.h"
#include "Web/UpdateCheck.h"

#include <Windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr const char* kManifestAsset = "manifest.json";
constexpr const char* kMinimalSuffix = "-minimal.zip";
constexpr size_t kSha256HexLength = 64;

Web::Job g_job;
std::atomic<bool> g_staged{ false };
std::atomic<bool> g_applyWanted{ false };

std::string g_handoff;

class InstallListener final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9*) override { UpdateInstall::OnFrame(); }
};

InstallListener g_listener;

std::string UpdaterRoot()
{
	return GetModRootPath("Updater");
}

std::string Combine(const std::string& folder, const char* name)
{
	if (folder.empty() || folder.back() == '\\')
		return folder + name;

	return folder + "\\" + name;
}

bool Exists(const std::string& path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void EmptyFolder(const std::string& folder)
{
	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA(Combine(folder, "*").c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
		return;

	do
	{
		if (found.cFileName[0] == '.' && (found.cFileName[1] == '\0' ||
			(found.cFileName[1] == '.' && found.cFileName[2] == '\0')))
		{
			continue;
		}

		const std::string path = Combine(folder, found.cFileName);

		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
		{
			EmptyFolder(path);
			RemoveDirectoryA(path.c_str());
			continue;
		}

		DeleteFileA(path.c_str());
	}
	while (FindNextFileA(search, &found) != 0);

	FindClose(search);
}

std::string Stamp()
{
	SYSTEMTIME now = {};
	GetSystemTime(&now);

	char text[32] = {};
	sprintf_s(text, "%04d%02d%02d-%02d%02d%02d", now.wYear, now.wMonth, now.wDay, now.wHour,
		now.wMinute, now.wSecond);

	return text;
}

bool StartsWithNoCase(const std::string& text, const char* prefix)
{
	const size_t length = strlen(prefix);
	return text.size() >= length && _strnicmp(text.c_str(), prefix, length) == 0;
}

bool EndsWithNoCase(const std::string& text, const char* suffix)
{
	const size_t length = strlen(suffix);
	return text.size() >= length &&
		_stricmp(text.c_str() + text.size() - length, suffix) == 0;
}

bool IsSafeRelativePath(const std::string& path)
{
	if (path.empty() || path[0] == '/' || path[0] == '\\' || path.find(':') != std::string::npos)
		return false;

	size_t cursor = 0;

	while (cursor < path.size())
	{
		const size_t slash = path.find_first_of("/\\", cursor);
		const size_t end = slash == std::string::npos ? path.size() : slash;

		if (end - cursor == 2 && path[cursor] == '.' && path[cursor + 1] == '.')
			return false;

		cursor = slash == std::string::npos ? path.size() : slash + 1;
	}

	return true;
}

bool IsAllowedEntry(const std::string& name)
{
	if (name.find('\0') != std::string::npos)
		return false;

	if (_stricmp(name.c_str(), MBTL_IM_ENTRY_DLL) == 0 ||
		_stricmp(name.c_str(), MBTL_IM_UPDATER_EXE) == 0 ||
		_stricmp(name.c_str(), MBTL_IM_MODLOADER_EXE) == 0)
	{
		return true;
	}

	if (!IsSafeRelativePath(name))
		return false;

	return StartsWithNoCase(name, MBTL_IM_ROOT_FOLDER "/Assets/") ||
		StartsWithNoCase(name, MBTL_IM_ROOT_FOLDER "\\Assets\\");
}

bool ValidateZip(const std::string& path, std::string& outError)
{
	std::vector<std::string> names;

	if (!ZipArchive::List(path, names))
	{
		outError = "the download is not a zip";
		return false;
	}

	bool hasDll = false;

	for (const std::string& name : names)
	{
		if (name.empty() || name.back() == '/' || name.back() == '\\')
			continue;

		if (!IsAllowedEntry(name))
		{
			outError = "the update zip holds a file that is not allowed: '" + name + "'";
			return false;
		}

		hasDll = hasDll || _stricmp(name.c_str(), MBTL_IM_ENTRY_DLL) == 0;
	}

	if (!hasDll)
	{
		outError = "the update zip has no " MBTL_IM_ENTRY_DLL;
		return false;
	}

	return true;
}

const GitHubRelease::Asset* PickPackage(const GitHubRelease::Release& release)
{
	const std::string minimalWanted = std::string(MBTL_IM_PACKAGE_PREFIX) + release.version + kMinimalSuffix;

	if (const GitHubRelease::Asset* const exactMinimal = release.FindAsset(minimalWanted.c_str()))
		return exactMinimal;

	if (const GitHubRelease::Asset* const minimal = release.FindAssetEndingWith(kMinimalSuffix))
		return minimal;

	const std::string wanted = std::string(MBTL_IM_PACKAGE_PREFIX) + release.version + ".zip";

	if (const GitHubRelease::Asset* const exact = release.FindAsset(wanted.c_str()))
		return exact;

	for (const GitHubRelease::Asset& asset : release.assets)
	{
		if (EndsWithNoCase(asset.name, ".zip") && asset.name.find("IM-Assets") == std::string::npos)
			return &asset;
	}

	return release.FindAssetEndingWith(".zip");
}

bool ExpectedSha256(const GitHubRelease::Release& release, const std::string& assetName,
	std::string& outSha)
{
	outSha.clear();

	const GitHubRelease::Asset* const manifest = release.FindAsset(kManifestAsset);

	if (manifest == nullptr)
		return false;

	std::string text;
	std::string error;

	if (!Http::GetText(manifest->url, text, error))
	{
		LOG("UpdateInstall: the manifest could not be read - %s", error.c_str());
		return false;
	}

	Json::Value root;

	if (!Json::Parse(text, root) || !root.IsObject())
		return false;

	if (_stricmp(root.MemberString("assetName").c_str(), assetName.c_str()) == 0)
	{
		outSha = root.MemberString("sha256");
		return outSha.size() == kSha256HexLength;
	}

	const Json::Value* const variants = root.Find("variants");

	if (variants != nullptr && variants->IsArray())
	{
		for (size_t i = 0; i < variants->Count(); ++i)
		{
			const Json::Value* const entry = variants->At(i);

			if (entry == nullptr || !entry->IsObject())
				continue;

			if (_stricmp(entry->MemberString("assetName").c_str(), assetName.c_str()) == 0)
			{
				outSha = entry->MemberString("sha256");
				return outSha.size() == kSha256HexLength;
			}
		}
	}

	return false;
}

bool WriteHandoff(const GitHubRelease::Release& release, const std::string& stage,
	std::string& outPath, std::string& outError)
{
	const std::string folder = Combine(UpdaterRoot(), "handoff");

	if (!CreateDirectoryTree(folder))
	{
		outError = "could not prepare the install (folder)";
		return false;
	}

	outPath = Combine(folder, (release.tag + "-" + Stamp() + ".ini").c_str());

	std::string body = "[Update]\r\n";
	body += "InstallRoot=" + GetGameDirectory() + "\r\n";
	body += "StagedRoot=" + stage + "\r\n";
	body += "BackupRoot=" + Combine(UpdaterRoot(), "backups") + "\r\n";
	body += "LogPath=" + Combine(Combine(UpdaterRoot(), "logs"), "updater.log") + "\r\n";
	body += "ParentPid=" + std::to_string(GetCurrentProcessId()) + "\r\n";
	body += "Tag=" + release.tag + "\r\n";
	body += "Version=" + release.version + "\r\n";
	body += "EntryDll=" MBTL_IM_ENTRY_DLL "\r\n";
	body += "SteamAppId=" MBTL_IM_STEAM_APP_ID "\r\n";
	body += "GameExe=" + Combine(GetGameDirectory(), MBTL_IM_GAME_EXE) + "\r\n";
	body += "Relaunch=1\r\n";

	FILE* file = nullptr;

	if (fopen_s(&file, outPath.c_str(), "wb") != 0 || file == nullptr)
	{
		outError = "could not prepare the install (file)";
		return false;
	}

	const bool ok = fwrite(body.data(), 1, body.size(), file) == body.size();
	fclose(file);

	if (!ok)
		outError = "could not prepare the install (file)";

	return ok;
}

std::string UpdaterPath(const std::string& stage)
{
	const std::string staged = Combine(stage, MBTL_IM_UPDATER_EXE);

	if (Exists(staged))
		return staged;

	return Combine(GetGameDirectory(), MBTL_IM_UPDATER_EXE);
}

bool PrepareFolders(const std::string& stage, const std::string& downloads, Web::Job& job)
{
	if (CreateDirectoryTree(stage) && CreateDirectoryTree(downloads) &&
		CreateDirectoryTree(Combine(UpdaterRoot(), "logs")))
	{
		return true;
	}

	job.SetError("could not create the updater folders");
	return false;
}

bool FetchPackage(const GitHubRelease::Asset& package, const std::string& archive, Web::Job& job)
{
	job.SetStep("downloading the update");
	job.SetSource(package.url);

	std::string error;

	if (!Http::Download(package.url, archive, &job, error))
	{
		job.SetError(error);
		return false;
	}

	if (!job.CancelRequested())
		return true;

	job.SetError("cancelled");
	return false;
}

bool VerifyPackage(const GitHubRelease::Release& release, const GitHubRelease::Asset& package,
	const std::string& archive, Web::Job& job)
{
	std::string expected;

	if (!ExpectedSha256(release, package.name, expected))
		return true;

	job.SetStep("checking the download");
	job.SetIndeterminate();

	std::string actual;
	std::string error;

	if (!Http::Sha256OfFile(archive, actual, error))
	{
		job.SetError(error);
		return false;
	}

	if (_stricmp(actual.c_str(), expected.c_str()) == 0)
		return true;

	DeleteFileA(archive.c_str());
	job.SetError("the download is damaged (checksum does not match). Try again");
	return false;
}

bool StagePackage(const std::string& archive, const std::string& stage, Web::Job& job)
{
	job.SetStep("checking the files");

	std::string error;

	if (!ValidateZip(archive, error))
	{
		job.SetError(error);
		return false;
	}

	job.SetStep("unpacking");
	EmptyFolder(stage);

	int files = 0;
	char status[192] = {};

	if (!ZipArchive::Extract(archive, stage, files, status, sizeof(status)))
	{
		job.SetError(status);
		return false;
	}

	if (!Exists(Combine(stage, MBTL_IM_ENTRY_DLL)))
	{
		job.SetError(MBTL_IM_ENTRY_DLL " is missing after unpacking");
		return false;
	}

	if (Exists(UpdaterPath(stage)))
		return true;

	job.SetError(MBTL_IM_UPDATER_EXE " is missing. Download the release and unzip it next to "
		MBTL_IM_GAME_EXE " yourself");
	return false;
}

bool RunJob(Web::Job& job)
{
	GitHubRelease::Release release;

	if (!UpdateCheck::CopyRelease(release))
	{
		job.SetError("check for updates first");
		return false;
	}

	const GitHubRelease::Asset* const package = PickPackage(release);

	if (package == nullptr)
	{
		job.SetError("that release has no zip to install");
		return false;
	}

	const std::string root = UpdaterRoot();
	const std::string stage = Combine(root, "stage");
	const std::string downloads = Combine(root, "download");
	const std::string archive = Combine(downloads, package->name.c_str());

	if (!PrepareFolders(stage, downloads, job))
		return false;

	if (!FetchPackage(*package, archive, job))
		return false;

	if (!VerifyPackage(release, *package, archive, job))
		return false;

	if (!StagePackage(archive, stage, job))
		return false;

	std::string handoff;
	std::string error;

	if (!WriteHandoff(release, stage, handoff, error))
	{
		job.SetError(error);
		return false;
	}

	g_handoff = handoff;
	g_staged.store(true);

	job.SetStep("ready to install");
	LOG("UpdateInstall: %s is staged in %s", release.tag.c_str(), stage.c_str());
	return true;
}

bool LaunchUpdater()
{
	const std::string stage = Combine(UpdaterRoot(), "stage");
	const std::string updater = UpdaterPath(stage);

	if (!Exists(updater) || g_handoff.empty())
		return false;

	std::string command = "\"" + updater + "\" --handoff \"" + g_handoff + "\"";

	STARTUPINFOA startup = {};
	PROCESS_INFORMATION process = {};
	startup.cb = sizeof(startup);

	const std::string root = GetGameDirectory();

	if (!CreateProcessA(updater.c_str(), &command[0], nullptr, nullptr, FALSE, 0, nullptr,
		root.c_str(), &startup, &process))
	{
		LOG("UpdateInstall: the updater could not be started (error %lu)", GetLastError());
		return false;
	}

	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return true;
}

}

bool UpdateInstall::IsBusy()
{
	return g_job.IsRunning();
}

bool UpdateInstall::IsStaged()
{
	return g_staged.load();
}

void UpdateInstall::Start()
{
	if (g_job.IsRunning() || g_staged.load())
		return;

	g_applyWanted.store(true);
	g_job.Start("starting", &RunJob);
}

void UpdateInstall::Cancel()
{
	g_applyWanted.store(false);
	g_job.Cancel();
}

void UpdateInstall::OnFrame()
{
	bool succeeded = false;

	if (g_job.TakeCompletion(succeeded) && !succeeded)
		g_applyWanted.store(false);

	if (!g_staged.load() || !g_applyWanted.exchange(false))
		return;

	if (!LaunchUpdater())
	{
		g_job.SetError("the updater did not start. Install the update by hand");
		return;
	}

	LOG("UpdateInstall: handing over to " MBTL_IM_UPDATER_EXE " and closing the game");
	ExitProcess(0);
}

IDeviceListener* UpdateInstall::Listener()
{
	return &g_listener;
}

void UpdateInstall::Read(Snapshot& out)
{
	out = {};

	g_job.Read(out.job);

	out.busy = g_job.IsRunning();
	out.staged = g_staged.load();
}
