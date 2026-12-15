#include "Stages/StageColour.h"

#include "Core/logger.h"
#include "Stages/CurrentStage.h"
#include "Stages/StageEffects.h"
#include "Stages/StageSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

namespace {

using StageColour::Colour;

constexpr const char* kSection = "StageColour";
constexpr const char* kBrightnessKey = "Brightness";
constexpr const char* kGlowKey = "Glow";
constexpr const char* kOffKey = "Off";
constexpr const char* kOn = "1";
constexpr int32_t kNoStage = -1;

std::map<int, Colour> g_colours;
int32_t g_stage = kNoStage;
bool g_changed = false;

float Number(const std::string& text, float most)
{
	char* end = nullptr;
	const float value = strtof(text.c_str(), &end);

	return end == text.c_str() || !std::isfinite(value) ? StageColour::kShipped : std::clamp(value, 0.0f, most);
}

std::string Text(float value)
{
	char text[32] = {};
	sprintf_s(text, "%g", value);

	return value == StageColour::kShipped ? std::string() : text;
}

Colour& Known(int stage)
{
	const auto known = g_colours.find(stage);

	if (known != g_colours.end())
		return known->second;

	return g_colours[stage] = {
		Number(StageSettings::Read(stage, kSection, kBrightnessKey), StageColour::kMostBrightness),
		Number(StageSettings::Read(stage, kSection, kGlowKey), StageColour::kMostGlow),
		StageSettings::Read(stage, kSection, kOffKey) == kOn,
	};
}

void Change(int stage, const char* key, float& value, float wanted, float most)
{
	if (!std::isfinite(wanted))
		return;

	value = std::clamp(wanted, 0.0f, most);
	g_changed = true;
	StageSettings::Write(stage, kSection, key, Text(value));
}

}

StageColour::Colour StageColour::Of(int stage)
{
	return Known(stage);
}

bool StageColour::Edited(int stage)
{
	const Colour& colour = Known(stage);

	return colour.brightness != kShipped || colour.glow != kShipped;
}

void StageColour::SetBrightness(int stage, float brightness)
{
	Change(stage, kBrightnessKey, Known(stage).brightness, brightness, kMostBrightness);
}

void StageColour::SetGlow(int stage, float glow)
{
	Change(stage, kGlowKey, Known(stage).glow, glow, kMostGlow);
}

void StageColour::SetOff(int stage, bool off)
{
	Known(stage).off = off;
	g_changed = true;
	StageSettings::Write(stage, kSection, kOffKey, off ? kOn : "");
}

void StageColour::Forget(int stage)
{
	SetBrightness(stage, kShipped);
	SetGlow(stage, kShipped);
}

void StageColour::Update()
{
	int32_t stage = kNoStage;

	if (!CurrentStage::Read(stage) || stage < 0 || (stage == g_stage && !g_changed))
		return;

	const Colour& colour = Known(stage);

	if (stage != g_stage && Edited(stage))
		LOG("StageColour: stage %d is drawn with brightness %g and glow %g%s", stage, colour.brightness, colour.glow,
			colour.off ? ", turned off" : "");

	g_stage = stage;
	g_changed = false;

	StageEffects::SetBrightness(colour.off ? kShipped : colour.brightness);
	StageEffects::SetGlow(colour.off ? kShipped : colour.glow);
}
