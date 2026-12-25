#pragma once

#include "Music/MusicAnchors.h"

namespace TrackLoader
{
	bool Install(const MusicAddresses& addresses);

	bool CanDefer();
	void DeferNext(bool defer);

	bool IsLoading();
	void* Collect();
	void Cancel();
}
