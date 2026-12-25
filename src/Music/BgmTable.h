#pragma once

#include "Game/GameOffsets.h"

namespace BgmTable
{
	inline constexpr int kNoTrack = -1;
	inline constexpr int kMaxSlotCount = GameOffsets::Music::kSlotCount;

	struct Entry
	{
		bool present;
		bool loops;
		double loopPos;
		int volume;
		int noRecording;
		char file[GameOffsets::Music::kSlotFileBytes + 1];
	};

	bool IsReady();
	int SlotCount();
	int LastPackSlot();
	bool IsValidId(int id);

	bool Read(int id, Entry& out);
	bool Bind(int id, const Entry& entry);
	bool IsPresent(int id);
	int CollectPresent(int* outIds, int maxIds);
	const char* DescribeSlot(int id);

	bool GetVolume(int id, int& out);
	bool SetVolume(int id, int volume);

	int CurrentId();
	int Playing();
	bool HasStream();
	bool SetStream(void* track);
	bool Unload();
	bool IsLoaded();
	bool IsStarted();
	bool IsMuted();

	int TrackVolume();
	int BaseVolume();
	bool SetTrackVolume(int value);
}
