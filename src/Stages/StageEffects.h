#pragma once

namespace StageEffects
{
	void Install();

	bool IsAvailable();
	bool GlowAvailable();
	const char* StatusText();

	void SetBrightness(float brightness);
	void SetGlow(float glow);

	unsigned long AdditiveDraws();
}
