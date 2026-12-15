#pragma once

namespace ReplayTransport
{
	using Keys_t = void(__cdecl*)();
	using SeekStep_t = void(__fastcall*)(void*, void*);

	void Install();
	bool IsAvailable();
	bool IsFast();

	void RunKeys(Keys_t original);
	void RunGuide(Keys_t original);
	void RunSeekStep(void* seek, SeekStep_t original);
	void Stop();
}
