#pragma once

namespace NetcodeChoice
{
	struct Values
	{
		int timeSyncInterval;
		bool timeSyncTail;
		bool timeSyncHalveGap;
		bool smoothRoundTrip;
	};

	Values GameDefaults();
	Values FromSettings();
	void Save(const Values& values);

	bool IsGameDefault(const Values& values);
	bool Same(const Values& a, const Values& b);
}
