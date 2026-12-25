#pragma once

#include <Windows.h>

#include <cstdint>
#include <vector>

namespace InjectedKeys
{
	struct Step
	{
		std::vector<int> keys;
		int holdFrames;
		int gapFrames;
	};

	bool Play(const std::vector<Step>& steps, DWORD timeoutMs);

	void OnFrame();

	bool IsDown(int virtualKey);
	void MergeScanCodes(uint8_t* keys, const uint8_t* previous);
}
