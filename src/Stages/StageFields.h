#pragma once

#include <cstdint>

namespace StageFields
{
	enum Id
	{
		Field_Scale,
		Field_Position,
		Field_Fov,
		Field_Horizon,
		Field_Tilt,
		Field_Turn,
		Field_ViewGrid,
		Field_Fog,
		Field_FogStart,
		Field_FogEnd,
		Field_FogColour,
		Field_Msaa,
		Field_Bloom,
		Field_ShadowLightType,
		Field_ShadowReflection,
		Field_ShadowSize,
		Field_ShadowStrength,
		Field_StageBloom,
		Field_StageBloomBrightness,
		Field_StageBloomPower,
		Field_StageBloomRed,
		Field_StageBloomGreen,
		Field_StageBloomBlue,
		Field_StageBloomBlur,
		Field_StageBloomTexture,
		Field_StageBloomOpacity,
		Field_Fxaa,
		Field_FxaaThreshold,
		Field_FxaaStrength,
		Field_COUNT
	};

	constexpr int kMostParts = 4;

	struct Value
	{
		float part[kMostParts];
	};

	struct Range
	{
		float least;
		float most;
	};

	void Install();
	void OnListRead();

	bool IsAvailable();
	const char* StatusText();

	Range RangeOf(Id id);
	int PartsOf(Id id);

	bool Of(int stage, Id id, Value& out);
	bool Shipped(int stage, Id id, Value& out);
	bool Edited(int stage, Id id);

	void Set(int stage, Id id, const Value& value);
	void Reset(int stage, Id id);
}
