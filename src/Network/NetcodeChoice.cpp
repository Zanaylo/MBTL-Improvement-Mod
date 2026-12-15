#include "Network/NetcodeChoice.h"

#include "Core/interfaces.h"
#include "Network/TimeSyncPatch.h"

namespace {

constexpr const char* kSection = "Netplay";

}

NetcodeChoice::Values NetcodeChoice::GameDefaults()
{
	return { TimeSyncPatch::kGameInterval, true, false, false };
}

NetcodeChoice::Values NetcodeChoice::FromSettings()
{
	return { g_settings.timeSyncInterval, g_settings.timeSyncTail, g_settings.timeSyncHalveGap,
		g_settings.smoothRoundTrip };
}

void NetcodeChoice::Save(const Values& values)
{
	Settings::SaveInt(kSection, "TimeSyncInterval", values.timeSyncInterval);
	Settings::SaveBool(kSection, "TimeSyncTail", values.timeSyncTail);
	Settings::SaveBool(kSection, "TimeSyncHalveGap", values.timeSyncHalveGap);
	Settings::SaveBool(kSection, "SmoothRoundTrip", values.smoothRoundTrip);
}

bool NetcodeChoice::IsGameDefault(const Values& values)
{
	return Same(values, GameDefaults());
}

bool NetcodeChoice::Same(const Values& a, const Values& b)
{
	return a.timeSyncInterval == b.timeSyncInterval && a.timeSyncTail == b.timeSyncTail &&
		a.timeSyncHalveGap == b.timeSyncHalveGap && a.smoothRoundTrip == b.smoothRoundTrip;
}
