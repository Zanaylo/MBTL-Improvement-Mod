#include "Overlay/Widgets/GekkoNetInstall.h"

#include "Addons/AddonManager.h"
#include "Addons/GekkoNetInstaller.h"
#include "Addons/GekkoNetOffer.h"
#include "Addons/GekkoNetPackage.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/Cards.h"

#include <imgui.h>

#include <string>

namespace {

using GekkoNetInstaller::State;
using GekkoNetOffer::Offer;

const char* ButtonFor(Offer offer)
{
	switch (offer)
	{
	case Offer::Install:
		return "Install GekkoNet";
	case Offer::Update:
		return "Update";
	default:
		return "Installed";
	}
}

void DrawButton(Offer offer)
{
	if (ImGui::Button(ButtonFor(offer)))
		GekkoNetInstaller::Start();
}

void DrawWorking()
{
	const int percent = GekkoNetInstaller::Percent();

	if (percent > 0)
		UiText::Muted("Downloading GekkoNet... %d%%", percent);
	else
		UiText::Muted("Downloading GekkoNet...");
}

void DrawVersion(Offer offer, const std::string& installed, const std::string& latest)
{
	if (offer == Offer::Install)
	{
		UiText::Muted("Another rollback netcode for online matches. Both players need it.");
		return;
	}

	if (offer == Offer::Update)
		UiText::Warn("Version %s is out, you have %s.", latest.c_str(), installed.c_str());
	else if (GekkoNetInstaller::IsChecking())
		UiText::Muted("Version %s. Looking for an update...", installed.c_str());
	else if (latest.empty())
		UiText::Muted("Version %s.", installed.c_str());
	else
		UiText::Muted("Version %s, up to date.", installed.c_str());
}

void DrawCard(Offer offer, State state, const std::string& installed, const std::string& latest)
{
	const Cards::Scope card("##gekkonetinstall");

	if (!card)
		return;

	ImGui::TextUnformatted("GekkoNet");

	if (state == State::Installed)
	{
		UiText::Warn("GekkoNet is ready. Restart the game to use it.");
		return;
	}

	DrawVersion(offer, installed, latest);

	if (state == State::Working)
	{
		DrawWorking();
		return;
	}

	if (state == State::Failed)
		UiText::Warn("GekkoNet was not installed: %s.", GekkoNetInstaller::Error().c_str());

	DrawButton(offer);
}

}

void GekkoNetInstall::Draw()
{
	const AddonManager::Record* const addon = AddonManager::Find(GekkoNetPackage::kId);

	if (addon != nullptr)
		GekkoNetInstaller::CheckForUpdate();

	const std::string installed = addon != nullptr ? addon->manifest.version : std::string();
	const std::string latest = GekkoNetInstaller::LatestVersion();
	const Offer offer = GekkoNetOffer::For(addon != nullptr, installed, latest);
	const State state = GekkoNetInstaller::Current();

	ImGui::BeginDisabled(offer == Offer::Nothing && state == State::Idle);
	DrawCard(offer, state, installed, latest);
	ImGui::EndDisabled();
}
