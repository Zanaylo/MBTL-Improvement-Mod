#pragma once

#include "Training/Dummy/InputFrame.h"

#include <cstdint>

namespace DummyScript
{
	using Frame = InputFrame;

	constexpr int kMaxFrames = 3000;
	constexpr int kMaxLibrary = 64;

	bool Parse(const char* text, Frame* out, int capacity, int& outCount, char* outError, int errorSize);

	bool HasSlotSupport();
	bool WriteToSlot(int slot, const char* text);
	bool ReadFromSlot(int slot, char* outText, int size);

	bool Play(int slot);
	void Stop();
	bool IsPlaying();
	int GetPlaybackFrame();

	void RefreshLibrary();
	int GetLibraryCount();
	const char* GetLibraryLabel(int index);
	int GetLibraryChara(int index);
	const char* GetLibraryName(int index);
	bool LoadFromLibrary(int index, char* outText, int size);
	bool Save(int player, const char* name, const char* text);
	bool DeleteFromLibrary(int index);

	const char* GetStatus();
}
