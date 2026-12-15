#include "Overlay/Window/PaletteHubMessages.h"

#include "Core/utils.h"
#include "Network/PaletteHub/PaletteHubSession.h"

namespace {

struct Message
{
	const char* code;
	const char* english;
};

const Message kMessages[] = {
	{ "network", "The palette server could not be reached. Check your connection." },
	{ PaletteHubMessages::kUnauthorized, "Steam did not accept the sign-in. Try again." },
	{ "steam_rejected", "Steam did not accept the sign-in. Try again." },
	{ PaletteHubMessages::kDuplicate, "This palette is already online." },
	{ "rate_limited", "You published too much today. Try again tomorrow." },
	{ "invalid_palette", "This file cannot be published. Save it again in the editor." },
	{ "forbidden", "Only the author can do that." },
	{ "not_found", "This is no longer online." },
	{ "pack_full", "A pack holds up to 500 palettes. Pick fewer characters." },
	{ PaletteHubMessages::kUnreadable, "The palette file could not be read." },
	{ PaletteHubMessages::kUnwritable, "The palette could not be saved to your palettes folder." },
};

}

const char* PaletteHubMessages::Describe(const PaletteHubProtocol::Error& error)
{
	for (const Message& message : kMessages)
	{
		if (error.code == message.code)
			return message.english;
	}

	return "The palette server failed. Try again later.";
}

const char* PaletteHubMessages::NoSteam()
{
	return "Steam is not available. Open Steam and try again.";
}

std::string PaletteHubMessages::QuotaText()
{
	PaletteHubProtocol::Quota quota;

	if (!PaletteHubSession::Quota(quota))
		return std::string();

	return Formatted("You can still publish %d single palette(s) and %d pack(s) in these 24 hours.",
		static_cast<int>(quota.palettesLeft), static_cast<int>(quota.packsLeft));
}
