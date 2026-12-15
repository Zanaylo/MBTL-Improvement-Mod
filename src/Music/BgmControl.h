#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace BgmControl
{
	bool Install(uint8_t* play, uint8_t* stop, uint8_t* start);
	bool IsHooked();
	const char* StatusText();
	const char* GetStatusText();
	bool RunsOnPresent();

	bool Play(int id);
	void Stop();
	void Release();
	void Reshuffle();
	void RefreshVolume();

	void OnPresent();
	void Remap(const std::vector<std::string>& before, const std::vector<std::string>& after);

	bool IsPinned();
	int PinnedId();
	int Current();
	bool IsSuppressed();
	int GetCharacter(int side);

	int GetLastRequested();
	int GetLastPlayed();
	long CallCount();
	const char* ReasonText();

	bool HasPending();
	void PendingText(char* out, size_t size);

	unsigned long GameThread();
	unsigned long PresentThread();
}
