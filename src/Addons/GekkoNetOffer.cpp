#include "Addons/GekkoNetOffer.h"

#include "ModLoader/AddonCatalog.h"

GekkoNetOffer::Offer GekkoNetOffer::For(bool installed, const std::string& installedVersion,
	const std::string& latestVersion)
{
	if (!installed)
		return Offer::Install;

	if (latestVersion.empty())
		return Offer::Nothing;

	const bool isNewer = AddonCatalog::NeedsUpdate(installedVersion, "", "", latestVersion, "", "");
	return isNewer ? Offer::Update : Offer::Nothing;
}
