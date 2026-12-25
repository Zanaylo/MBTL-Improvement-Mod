#include "Performance/StageResolution.h"

namespace {

struct Step
{
	const char* name;
	StageResolution::Size size;
};

constexpr Step kSteps[StageResolution::kCount] = {
	{ "270p", { 480, 270 } },
	{ "360p", { 640, 360 } },
	{ "540p", { 960, 540 } },
	{ "720p", { StageResolution::kGameWidth, StageResolution::kGameHeight } },
	{ "1080p", { 1920, 1080 } },
	{ "1440p", { 2560, 1440 } },
	{ "4K", { 3840, 2160 } },
};

}

int StageResolution::Clamp(int level)
{
	return level >= 0 && level < kCount ? level : kGame;
}

const char* StageResolution::Name(int level)
{
	return kSteps[Clamp(level)].name;
}

StageResolution::Size StageResolution::SizeOf(int level)
{
	return kSteps[Clamp(level)].size;
}

bool StageResolution::Replaces(int level, bool potato)
{
	const int clamped = Clamp(level);
	return clamped < kGame || (clamped > kGame && !potato);
}
