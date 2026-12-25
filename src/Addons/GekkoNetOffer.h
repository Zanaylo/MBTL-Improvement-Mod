#pragma once

#include <string>

namespace GekkoNetOffer
{
	enum class Offer
	{
		Install,
		Update,
		Nothing
	};

	Offer For(bool installed, const std::string& installedVersion, const std::string& latestVersion);
}
