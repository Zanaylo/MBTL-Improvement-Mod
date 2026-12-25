#include "Music/BgmTable.h"

#include "Core/utils.h"
#include "Music/MusicAnchors.h"

#include <windows.h>

#include <cstring>

namespace {

namespace Music = GameOffsets::Music;

constexpr int kStarted = 1;
constexpr int32_t kPresent = 1;
constexpr int32_t kAbsent = 0;

struct SlotName
{
	int first;
	int last;
	const char* text;
};

constexpr SlotName kSlotNames[] = {
	{ 1, 35, "Stage theme" },
	{ 40, 40, "Main menu" },
	{ 41, 41, "Network menu" },
	{ 45, 45, "Customize" },
	{ 46, 46, "Options / gallery" },
	{ 50, 62, "Story" },
	{ 70, 71, "Ending" },
	{ 82, 82, "Continue" },
	{ 83, 83, "Game over" },
	{ 84, 84, "VS screen" },
	{ 90, 90, "Training stage" },
	{ 91, 91, "Training stage outside training" },
	{ 92, 93, "Stage theme" },
	{ 98, 98, "Win demo" },
	{ 99, 99, "Character select" },
};

constexpr int kFirstFreeSlot = 100;
constexpr const char* kFreeSlot = "Free slot";
constexpr int kWindowSlots = 1;

bool WriteMemory(uintptr_t address, const void* source, size_t size)
{
	if (address == 0)
		return false;

	__try
	{
		std::memcpy(reinterpret_cast<void*>(address), source, size);
		return true;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

uintptr_t SlotAddress(int id)
{
	const uintptr_t table = MusicAnchors::Get().table;

	if (table == 0 || !BgmTable::IsValidId(id))
		return 0;

	return table + static_cast<uintptr_t>(id) * Music::kSlotBytes;
}

template <typename T>
T Field(const uint8_t* raw, uintptr_t offset)
{
	T value{};
	std::memcpy(&value, raw + offset, sizeof(T));
	return value;
}

template <typename T>
void SetField(uint8_t* raw, uintptr_t offset, const T& value)
{
	std::memcpy(raw + offset, &value, sizeof(T));
}

template <typename T>
bool WriteField(int id, uintptr_t offset, const T& value)
{
	const uintptr_t slot = SlotAddress(id);
	return slot != 0 && WriteMemory(slot + offset, &value, sizeof(T));
}

int ReadGlobal(uintptr_t address, int fallback)
{
	int value = fallback;

	if (address == 0 || !TryRead(address, value))
		return fallback;

	return value;
}

}

bool BgmTable::IsReady()
{
	return MusicAnchors::Get().table != 0;
}

int BgmTable::SlotCount()
{
	return Music::kSlotCount;
}

int BgmTable::LastPackSlot()
{
	return SlotCount() - 1 - kWindowSlots;
}

bool BgmTable::IsValidId(int id)
{
	return id >= 0 && id < SlotCount();
}

bool BgmTable::Read(int id, Entry& out)
{
	const uintptr_t slot = SlotAddress(id);
	uint8_t raw[Music::kSlotBytes] = {};

	if (slot == 0 || !TryReadMemory(raw, reinterpret_cast<const void*>(slot), sizeof(raw)))
		return false;

	out.present = Field<int32_t>(raw, Music::kSlotPresent) != kAbsent;
	out.loops = Field<uint8_t>(raw, Music::kSlotLoop) != 0;
	out.loopPos = Field<double>(raw, Music::kSlotLoopPosition);
	out.volume = Field<int32_t>(raw, Music::kSlotVolume);
	out.noRecording = Field<int32_t>(raw, Music::kSlotNoRecording);

	std::memcpy(out.file, raw + Music::kSlotFile, Music::kSlotFileBytes);
	out.file[Music::kSlotFileBytes] = '\0';
	return true;
}

bool BgmTable::Bind(int id, const Entry& entry)
{
	const uintptr_t slot = SlotAddress(id);

	if (slot == 0)
		return false;

	uint8_t raw[Music::kSlotBytes] = {};

	SetField<int32_t>(raw, Music::kSlotRoot, Music::kRootBgm);
	SetField<int32_t>(raw, Music::kSlotPresent, kPresent);
	SetField<uint8_t>(raw, Music::kSlotLoop, entry.loops ? 1 : 0);
	SetField<double>(raw, Music::kSlotLoopPosition, entry.loopPos);
	SetField<int32_t>(raw, Music::kSlotVolume, entry.volume >= 0 ? entry.volume : Music::kFullVolume);
	SetField<int32_t>(raw, Music::kSlotNoRecording, entry.noRecording);
	strncpy_s(reinterpret_cast<char*>(raw + Music::kSlotFile), Music::kSlotFileBytes, entry.file, _TRUNCATE);

	return WriteMemory(slot, raw, sizeof(raw));
}

bool BgmTable::IsPresent(int id)
{
	const uintptr_t slot = SlotAddress(id);
	int32_t present = kAbsent;

	return slot != 0 && TryRead(slot + Music::kSlotPresent, present) && present != kAbsent;
}

int BgmTable::CollectPresent(int* outIds, int maxIds)
{
	if (outIds == nullptr || maxIds <= 0)
		return 0;

	int count = 0;

	for (int id = 0; id < SlotCount() && count < maxIds; ++id)
	{
		if (!IsPresent(id))
			continue;

		outIds[count] = id;
		++count;
	}

	return count;
}

const char* BgmTable::DescribeSlot(int id)
{
	for (const SlotName& name : kSlotNames)
	{
		if (id >= name.first && id <= name.last)
			return name.text;
	}

	if (id >= kFirstFreeSlot && id < SlotCount())
		return kFreeSlot;

	return "";
}

bool BgmTable::GetVolume(int id, int& out)
{
	const uintptr_t slot = SlotAddress(id);
	return slot != 0 && TryRead(slot + Music::kSlotVolume, out);
}

bool BgmTable::SetVolume(int id, int volume)
{
	return WriteField<int32_t>(id, Music::kSlotVolume, volume);
}

int BgmTable::CurrentId()
{
	return ReadGlobal(MusicAnchors::Get().currentId, kNoTrack);
}

int BgmTable::Playing()
{
	if (!HasStream() || !IsStarted())
		return kNoTrack;

	return CurrentId();
}

bool BgmTable::SetStream(void* track)
{
	return WriteMemory(MusicAnchors::Get().stream, &track, sizeof(track));
}

bool BgmTable::Unload()
{
	const int unloaded = 0;
	return WriteMemory(MusicAnchors::Get().loaded, &unloaded, sizeof(unloaded));
}

bool BgmTable::HasStream()
{
	return ReadGlobal(MusicAnchors::Get().stream, 0) != 0;
}

bool BgmTable::IsLoaded()
{
	return ReadGlobal(MusicAnchors::Get().loaded, 0) != 0;
}

bool BgmTable::IsStarted()
{
	return ReadGlobal(MusicAnchors::Get().state, kStarted) == kStarted;
}

bool BgmTable::IsMuted()
{
	return ReadGlobal(MusicAnchors::Get().muted, 0) != 0;
}

int BgmTable::TrackVolume()
{
	return ReadGlobal(MusicAnchors::Get().trackVolume, Music::kFullVolume);
}

int BgmTable::BaseVolume()
{
	return ReadGlobal(MusicAnchors::Get().baseVolume, 0);
}

bool BgmTable::SetTrackVolume(int value)
{
	return WriteMemory(MusicAnchors::Get().trackVolume, &value, sizeof(value));
}
