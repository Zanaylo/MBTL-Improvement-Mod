#pragma once

namespace StageColour
{
	constexpr float kShipped = 1.0f;
	constexpr float kMostBrightness = 4.0f;
	constexpr float kMostGlow = 4.0f;

	struct Colour
	{
		float brightness;
		float glow;
		bool off;
	};

	Colour Of(int stage);
	bool Edited(int stage);

	void SetBrightness(int stage, float brightness);
	void SetGlow(int stage, float glow);
	void SetOff(int stage, bool off);
	void Forget(int stage);

	void Update();
}
