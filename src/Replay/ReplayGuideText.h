#pragma once

#include <cstddef>

struct ReplayGuideLabels
{
	const char* confirm;
	const char* stepFrame;
	const char* rewind;
	const char* skip;
	const char* slow;
	const char* fast;
	const char* previousRound;
	const char* nextRound;
};

namespace ReplayGuideText
{
	void Compose(const ReplayGuideLabels& labels, char* out, size_t size);
}
