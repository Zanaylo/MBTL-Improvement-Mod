#include "Addons/GekkoNetInstaller.h"

#include "Addons/AddonManager.h"
#include "Addons/GekkoNetPackage.h"
#include "Core/ZipArchive.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "ModLoader/AddonReleaseFetch.h"
#include "Web/Http.h"
#include "Web/Job.h"

#include <Windows.h>

#include <cstring>
#include <mutex>

namespace {

constexpr const char* kRepository = "https://github.com/Zanaylo/Uni2-GekkoNet-Addon";
constexpr const char* kArchiveName = "\\gekkonet-download.zip";

Web::Job g_job;
Web::Job g_check;
std::mutex g_latestLock;
std::string g_latest;

std::string InstallFolder()
{
	const AddonManager::Record* const installed = AddonManager::Find(GekkoNetPackage::kId);

	if (installed != nullptr)
		return installed->folder;

	std::string root = AddonManager::Root();

	while (!root.empty() && (root.back() == '\\' || root.back() == '/'))
		root.pop_back();

	return root + "\\" + GekkoNetPackage::kFolder;
}

bool MatchesChecksum(const std::string& archive, const std::string& expected, std::string& outError)
{
	std::string actual;

	if (!AddonCatalog::IsValidSha256Hex(expected))
	{
		outError = "the release has no checksum, so the download cannot be checked";
		return false;
	}

	if (!Http::Sha256OfFile(archive, actual, outError))
		return false;

	if (_stricmp(actual.c_str(), expected.c_str()) == 0)
		return true;

	outError = "the download does not match the release checksum";
	return false;
}

bool FetchRelease(AddonCatalog::ReleaseManifest& out, std::string& outError)
{
	return AddonReleaseFetch::Manifest(GetModRootPath(AddonReleaseFetch::kCacheFolder), kRepository, out, outError);
}

bool DownloadAndInstall(Web::Job& job, const std::string& archive, const std::string& folder, std::string& outError)
{
	AddonCatalog::ReleaseManifest release;

	if (!FetchRelease(release, outError))
		return false;

	if (!AddonCatalog::IsTrustedGitHubUrl(release.downloadUrl))
	{
		outError = "the release has no download on GitHub";
		return false;
	}

	if (!Http::Download(release.downloadUrl, archive, &job, outError) ||
		!MatchesChecksum(archive, release.sha256, outError) ||
		!GekkoNetPackage::Install(archive, folder, outError))
	{
		return false;
	}

	LOG("GekkoNet install: version %s is in the add-ons folder, it loads on the next start", release.version.c_str());
	return true;
}

bool Run(Web::Job& job, const std::string& folder)
{
	const std::string archive = GetModRootPath(AddonReleaseFetch::kCacheFolder) + kArchiveName;
	ZipArchive::MakeFolders(archive);

	std::string error;
	const bool installed = DownloadAndInstall(job, archive, folder, error);
	DeleteFileA(archive.c_str());

	if (installed)
		return true;

	LOG("GekkoNet install failed: %s", error.c_str());
	job.SetError(error);
	return false;
}

bool Check(Web::Job& job, const std::string& folder)
{
	GekkoNetPackage::RemoveReplaced(folder);

	AddonCatalog::ReleaseManifest release;
	std::string error;

	if (!FetchRelease(release, error))
	{
		LOG("GekkoNet update check: %s", error.c_str());
		job.SetError(error);
		return false;
	}

	const std::string& latest = release.version.empty() ? release.tag : release.version;
	LOG("GekkoNet update check: %s is the latest", latest.c_str());

	const std::lock_guard<std::mutex> guard(g_latestLock);
	g_latest = latest;
	return true;
}

Web::Job::Status Status()
{
	Web::Job::Status status = {};
	g_job.Read(status);
	return status;
}

}

void GekkoNetInstaller::Start()
{
	const std::string folder = InstallFolder();
	g_job.Start("Downloading GekkoNet", [folder](Web::Job& job) { return Run(job, folder); });
}

void GekkoNetInstaller::CheckForUpdate()
{
	static bool s_checked = false;

	if (s_checked || !g_settings.checkForUpdates)
		return;

	s_checked = true;
	const std::string folder = InstallFolder();
	g_check.Start("Checking GekkoNet", [folder](Web::Job& job) { return Check(job, folder); });
}

bool GekkoNetInstaller::IsChecking()
{
	return g_check.IsRunning();
}

std::string GekkoNetInstaller::LatestVersion()
{
	const std::lock_guard<std::mutex> guard(g_latestLock);
	return g_latest;
}

GekkoNetInstaller::State GekkoNetInstaller::Current()
{
	switch (Status().state)
	{
	case Web::Job::State_Running:
		return State::Working;
	case Web::Job::State_Done:
		return State::Installed;
	case Web::Job::State_Failed:
		return State::Failed;
	default:
		return State::Idle;
	}
}

int GekkoNetInstaller::Percent()
{
	return Status().percent;
}

std::string GekkoNetInstaller::Error()
{
	return Status().error;
}
