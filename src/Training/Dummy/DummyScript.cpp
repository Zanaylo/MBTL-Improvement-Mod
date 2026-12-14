#include "Training/Dummy/DummyScript.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Palette/Characters.h"
#include "Palette/PaletteOwner.h"
#include "Training/Dummy/TrainingInputMap.h"
#include "Training/GameState.h"
#include "Training/Players.h"

#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

namespace Chara = GameOffsets::Meter::Chara;
namespace Dummy = GameOffsets::Dummy;

struct LibraryEntry
{
	int chara;
	char name[64];
	char label[128];
	char path[MAX_PATH];
};

LibraryEntry g_library[DummyScript::kMaxLibrary] = {};
int g_libraryCount = 0;
int g_scannedP1 = -2;
int g_scannedP2 = -2;
char g_status[160] = "";

int ButtonBit(char c)
{
	switch (std::toupper(static_cast<unsigned char>(c)))
	{
	case 'A': return 0;
	case 'B': return 1;
	case 'C': return 2;
	case 'D': return 3;
	default: return -1;
	}
}

uint32_t PackFrame(uint8_t lever, uint8_t buttons)
{
	const uint32_t side = (static_cast<uint32_t>(lever) << 8) | (buttons & 0x0Fu);
	return (side << 16) | side;
}

bool AppendFrame(DummyScript::Frame* out, int capacity, int& count, uint8_t lever, uint8_t buttons,
	char* error, int errorSize)
{
	if (count >= capacity)
	{
		if (error != nullptr && errorSize > 0)
			sprintf_s(error, errorSize, "script exceeds %d frames", capacity);

		return false;
	}

	out[count].lever = lever;
	out[count].buttons = buttons;
	++count;
	return true;
}

bool ParseLine(const char* line, int lineNumber, uint8_t& heldLever, uint8_t& heldButtons,
	DummyScript::Frame* out, int capacity, int& count, char* error, int errorSize)
{
	while (*line == ' ' || *line == '\t')
		++line;

	if (*line == '\0' || *line == '#' || *line == ';')
		return true;

	const char* end = line;
	while (*end != '\0' && *end != ' ' && *end != '\t' && *end != '\r' && *end != '\n')
		++end;

	const int len = static_cast<int>(end - line);
	if (len <= 0)
		return true;

	if (len >= 2 && (line[0] == 'W' || line[0] == 'w'))
	{
		int wait = 0;
		for (int i = 1; i < len; ++i)
		{
			if (!std::isdigit(static_cast<unsigned char>(line[i])))
			{
				if (error != nullptr && errorSize > 0)
					sprintf_s(error, errorSize, "line %d: bad wait count", lineNumber);
				return false;
			}
			wait = wait * 10 + (line[i] - '0');
		}

		for (int i = 0; i < wait; ++i)
		{
			if (!AppendFrame(out, capacity, count, heldLever, heldButtons, error, errorSize))
				return false;
		}
		return true;
	}

	if (len == 3 && line[0] == '[' && line[2] == ']')
	{
		if (line[1] >= '1' && line[1] <= '9')
		{
			heldLever = static_cast<uint8_t>(line[1] - '0');
			if (heldLever == 5)
				heldLever = 0;
			return true;
		}

		const int bit = ButtonBit(line[1]);
		if (bit >= 0)
		{
			heldButtons = static_cast<uint8_t>(heldButtons | (1u << bit));
			return true;
		}

		if (error != nullptr && errorSize > 0)
			sprintf_s(error, errorSize, "line %d: unknown hold", lineNumber);
		return false;
	}

	if (len == 3 && line[0] == ']' && line[2] == '[')
	{
		if (line[1] >= '1' && line[1] <= '9')
		{
			heldLever = 0;
			return true;
		}

		const int bit = ButtonBit(line[1]);
		if (bit >= 0)
		{
			heldButtons = static_cast<uint8_t>(heldButtons & ~(1u << bit));
			return true;
		}

		if (error != nullptr && errorSize > 0)
			sprintf_s(error, errorSize, "line %d: unknown release", lineNumber);
		return false;
	}

	int split = 0;
	while (split < len && line[split] >= '1' && line[split] <= '9')
		++split;

	uint8_t buttons = 0;
	for (int i = split; i < len; ++i)
	{
		if (line[i] == '+')
			continue;

		const int bit = ButtonBit(line[i]);
		if (bit < 0)
		{
			if (error != nullptr && errorSize > 0)
				sprintf_s(error, errorSize, "line %d: unexpected '%c'", lineNumber, line[i]);
			return false;
		}

		buttons = static_cast<uint8_t>(buttons | (1u << bit));
	}

	if (split == 0 && buttons == 0)
	{
		if (error != nullptr && errorSize > 0)
			sprintf_s(error, errorSize, "line %d: empty step", lineNumber);
		return false;
	}

	if (split == 0)
	{
		return AppendFrame(out, capacity, count, heldLever, static_cast<uint8_t>(heldButtons | buttons),
			error, errorSize);
	}

	for (int i = 0; i < split; ++i)
	{
		uint8_t lever = static_cast<uint8_t>(line[i] - '0');
		if (lever == 5)
			lever = 0;

		const uint8_t frameButtons = (i + 1 == split)
			? static_cast<uint8_t>(heldButtons | buttons)
			: heldButtons;

		if (!AppendFrame(out, capacity, count, lever, frameButtons, error, errorSize))
			return false;
	}

	return true;
}

uintptr_t RecorderBase()
{
	return TrainingInputMap::Addresses().recorder;
}

uintptr_t ReadContainerAddress()
{
	const uintptr_t recorder = RecorderBase();
	if (recorder == 0)
		return 0;

	uint32_t ptr = 0;
	if (!TryRead(recorder + Dummy::kRecorderContainerPtr, ptr) || ptr == 0)
		return 0;

	return static_cast<uintptr_t>(ptr);
}

bool SetRecorderField(uintptr_t offset, uint32_t value)
{
	const uintptr_t recorder = RecorderBase();
	return recorder != 0 && TryWrite(recorder + offset, value);
}

uint32_t GetRecorderField(uintptr_t offset)
{
	const uintptr_t recorder = RecorderBase();
	uint32_t value = 0;
	if (recorder != 0)
		TryRead(recorder + offset, value);

	return value;
}

void ClearAiFlags()
{
	const uint8_t off = 0;
	for (int i = 0; i < 2; ++i)
	{
		const uintptr_t chara = Players::Chara(i);
		if (chara != 0)
			TryWrite(chara + Chara::kAiControlled, off);
	}
}

std::string ScriptsRoot()
{
	return GetModRootPath("Training\\Scripts");
}

std::string CharaFolder(int chara)
{
	if (chara < 0)
		return "";

	char buf[64] = {};
	sprintf_s(buf, "%02d_%s", chara, Characters::Name(chara));
	for (char* p = buf; *p != '\0'; ++p)
	{
		if (*p == '/' || *p == '\\' || *p == ':' || *p == '*' || *p == '?' || *p == '"')
			*p = '_';
	}

	return ScriptsRoot() + "\\" + buf;
}

void AddFolder(int chara)
{
	const std::string folder = CharaFolder(chara);
	if (folder.empty())
		return;

	WIN32_FIND_DATAA found = {};
	const HANDLE search = FindFirstFileA((folder + "\\*.txt").c_str(), &found);
	if (search == INVALID_HANDLE_VALUE)
		return;

	do
	{
		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
			continue;

		if (g_libraryCount >= DummyScript::kMaxLibrary)
			break;

		LibraryEntry& entry = g_library[g_libraryCount];
		std::string name(found.cFileName);
		const size_t dot = name.find_last_of('.');
		if (dot != std::string::npos)
			name = name.substr(0, dot);

		entry.chara = chara;
		strncpy_s(entry.name, name.c_str(), _TRUNCATE);
		sprintf_s(entry.label, "%s / %s", Characters::Name(chara), name.c_str());
		sprintf_s(entry.path, "%s\\%s", folder.c_str(), found.cFileName);
		++g_libraryCount;
	}
	while (FindNextFileA(search, &found));

	FindClose(search);
}

void Rescan(int p1, int p2)
{
	g_libraryCount = 0;
	g_scannedP1 = p1;
	g_scannedP2 = p2;

	AddFolder(p2);
	if (p1 != p2)
		AddFolder(p1);
}

bool IsNeutral(uint32_t word)
{
	return (word & 0xFFFFu) == 0 && (word >> 16) == 0;
}

uint32_t FrameWord(uintptr_t container, uint32_t start, int index)
{
	uint32_t word = 0;
	const uintptr_t at = container + Dummy::kRecorderDataBase + start + static_cast<uintptr_t>(index) * 4;
	TryRead(at, word);
	return word;
}

int CountNonNeutral(uintptr_t container, uint32_t start, int frames)
{
	if (start >= Dummy::kRecorderDataSize || frames <= 0)
		return 0;

	int count = 0;
	for (int i = 0; i < frames; ++i)
	{
		if (!IsNeutral(FrameWord(container, start, i)))
			++count;
	}
	return count;
}

int MeasureExtent(uintptr_t container, uint32_t start, int frames)
{
	if (start >= Dummy::kRecorderDataSize)
		return 0;

	int last = -1;
	for (int i = 0; i < frames; ++i)
	{
		if (!IsNeutral(FrameWord(container, start, i)))
			last = i;
	}
	return last + 1;
}

}

bool DummyScript::Parse(const char* text, Frame* out, int capacity, int& outCount, char* outError, int errorSize)
{
	outCount = 0;
	if (outError != nullptr && errorSize > 0)
		outError[0] = '\0';

	if (text == nullptr || out == nullptr || capacity <= 0)
		return false;

	uint8_t heldLever = 0;
	uint8_t heldButtons = 0;
	int lineNumber = 1;
	const char* p = text;

	while (*p != '\0')
	{
		const char* nl = p;
		while (*nl != '\0' && *nl != '\n')
			++nl;

		char line[256] = {};
		const size_t len = static_cast<size_t>(nl - p);
		const size_t copy = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
		std::memcpy(line, p, copy);
		line[copy] = '\0';

		if (!ParseLine(line, lineNumber, heldLever, heldButtons, out, capacity, outCount, outError, errorSize))
			return false;

		p = (*nl == '\n') ? nl + 1 : nl;
		++lineNumber;
	}

	return true;
}

bool DummyScript::HasSlotSupport()
{
	return RecorderBase() != 0;
}

bool DummyScript::WriteToSlot(int slot, const char* text)
{
	if (slot < 0 || slot >= Dummy::kRecorderSlotCount)
	{
		sprintf_s(g_status, "slot %d is out of range", slot + 1);
		return false;
	}

	if (!GameState::AllowsTrainingTools())
	{
		sprintf_s(g_status, "not in a match");
		return false;
	}

	const uintptr_t container = ReadContainerAddress();
	if (container == 0)
	{
		sprintf_s(g_status, "recording buffer unavailable (enter training first)");
		return false;
	}

	static Frame frames[kMaxFrames];
	int count = 0;
	char error[128] = {};

	if (!Parse(text, frames, kMaxFrames, count, error, sizeof(error)))
	{
		sprintf_s(g_status, "%s", error[0] != '\0' ? error : "could not parse script");
		return false;
	}

	if (count <= 0)
	{
		sprintf_s(g_status, "script has no frames");
		return false;
	}

	const int maxSlotFrames = Dummy::kRecorderSlotFrames;
	if (count > maxSlotFrames)
		count = maxSlotFrames;

	const uint32_t start = static_cast<uint32_t>(slot) * Dummy::kRecorderSlotSpan;
	const uint32_t bytes = static_cast<uint32_t>(count) * 4u;
	const uintptr_t data = container + Dummy::kRecorderDataBase + start;

	for (int i = 0; i < count; ++i)
	{
		const uint32_t packed = PackFrame(frames[i].lever, frames[i].buttons);
		if (!TryWrite(data + static_cast<uintptr_t>(i) * 4, packed))
		{
			sprintf_s(g_status, "could not write slot %d", slot + 1);
			return false;
		}
	}

	const uintptr_t record = container + Dummy::kRecorderTakeTable +
		static_cast<uintptr_t>(slot) * Dummy::kRecorderTakeStride;

	if (!TryWrite(record + Dummy::kRecorderTakeStart, start) ||
		!TryWrite(record + Dummy::kRecorderTakeLength, bytes))
	{
		sprintf_s(g_status, "could not update slot %d header", slot + 1);
		return false;
	}

	sprintf_s(g_status, "wrote %d frames to slot %d", count, slot + 1);
	LOG("DummyScript: %s", g_status);
	return true;
}

bool DummyScript::ReadFromSlot(int slot, char* outText, int size)
{
	if (outText == nullptr || size <= 0)
		return false;

	if (slot < 0 || slot >= Dummy::kRecorderSlotCount)
	{
		sprintf_s(g_status, "slot %d is out of range", slot + 1);
		return false;
	}

	if (!GameState::AllowsTrainingTools())
	{
		sprintf_s(g_status, "not in a match");
		return false;
	}

	const uintptr_t container = ReadContainerAddress();
	if (container == 0)
	{
		sprintf_s(g_status, "recording buffer unavailable");
		return false;
	}

	const uintptr_t record = container + Dummy::kRecorderTakeTable +
		static_cast<uintptr_t>(slot) * Dummy::kRecorderTakeStride;

	uint32_t start = 0;
	uint32_t bytes = 0;
	if (!TryRead(record + Dummy::kRecorderTakeStart, start) ||
		!TryRead(record + Dummy::kRecorderTakeLength, bytes))
	{
		sprintf_s(g_status, "could not read slot %d", slot + 1);
		return false;
	}

	int frames = static_cast<int>(bytes / 4u);
	uint32_t position = start;

	const bool recordSane = bytes > 0 && bytes <= Dummy::kRecorderDataSize &&
		start < Dummy::kRecorderDataSize && start + bytes <= Dummy::kRecorderDataSize;

	if (!recordSane || CountNonNeutral(container, start, frames) == 0)
	{
		const uint32_t mine = static_cast<uint32_t>(slot) * Dummy::kRecorderSlotSpan;
		const int used = MeasureExtent(container, mine, Dummy::kRecorderSlotFrames);
		if (used > 0)
		{
			position = mine;
			frames = recordSane && frames <= Dummy::kRecorderSlotFrames ? frames : used;
		}
		else if (!recordSane)
		{
			sprintf_s(g_status, "slot %d has no recording", slot + 1);
			return false;
		}
	}

	if (frames <= 0)
	{
		sprintf_s(g_status, "slot %d is empty", slot + 1);
		return false;
	}

	const uintptr_t data = container + Dummy::kRecorderDataBase + position;

	int lowCount = 0;
	int highCount = 0;
	for (int i = 0; i < frames; ++i)
	{
		uint32_t word = 0;
		if (!TryRead(data + static_cast<uintptr_t>(i) * 4, word))
			break;

		if ((word & 0xFFFFu) != 0)
			++lowCount;
		if ((word >> 16) != 0)
			++highCount;
	}
	const bool useHigh = highCount > lowCount;

	int written = 0;
	uint8_t heldLever = 0;
	uint8_t heldButtons = 0;
	int runLever = -1;
	int runButtons = 0;
	int runLength = 0;

	auto flush = [&]()
	{
		if (runLength <= 0 || written >= size - 32)
			return;

		if (runLever != heldLever)
		{
			if (heldLever != 0)
				written += sprintf_s(outText + written, size - written, "]%d[\n", heldLever);
			if (runLever != 0)
				written += sprintf_s(outText + written, size - written, "[%d]\n", runLever);

			heldLever = static_cast<uint8_t>(runLever);
		}

		for (int bit = 0; bit < 4; ++bit)
		{
			const uint8_t mask = static_cast<uint8_t>(1u << bit);
			const char name = "ABCD"[bit];

			if ((runButtons & mask) && !(heldButtons & mask))
				written += sprintf_s(outText + written, size - written, "[%c]\n", name);
			else if (!(runButtons & mask) && (heldButtons & mask))
				written += sprintf_s(outText + written, size - written, "]%c[\n", name);
		}

		heldButtons = static_cast<uint8_t>(runButtons);
		written += sprintf_s(outText + written, size - written, "W%d\n", runLength);
	};

	for (int i = 0; i < frames && written < size - 64; ++i)
	{
		uint32_t word = 0;
		if (!TryRead(data + static_cast<uintptr_t>(i) * 4, word))
			break;

		if (useHigh)
			word >>= 16;

		const int lever = static_cast<int>((word >> 8) & 0xFFu);
		const int buttons = static_cast<int>(word & 0x0Fu);

		if (lever == runLever && buttons == runButtons)
		{
			++runLength;
			continue;
		}

		flush();
		runLever = lever;
		runButtons = buttons;
		runLength = 1;
	}

	flush();

	if (heldLever != 0 && written < size - 8)
		written += sprintf_s(outText + written, size - written, "]%d[\n", heldLever);

	for (int bit = 0; bit < 4 && written < size - 8; ++bit)
	{
		if (heldButtons & (1u << bit))
			written += sprintf_s(outText + written, size - written, "]%c[\n", "ABCD"[bit]);
	}

	outText[written < size ? written : size - 1] = '\0';
	sprintf_s(g_status, "read %d frames out of slot %d", frames, slot + 1);
	return true;
}

bool DummyScript::Play(int slot)
{
	if (slot < 0 || slot >= Dummy::kRecorderSlotCount)
	{
		sprintf_s(g_status, "slot %d is out of range", slot + 1);
		return false;
	}

	if (!GameState::AllowsTrainingTools())
	{
		sprintf_s(g_status, "not in a match");
		return false;
	}

	const uintptr_t container = ReadContainerAddress();
	if (container == 0)
	{
		sprintf_s(g_status, "recording buffer unavailable");
		return false;
	}

	const uintptr_t record = container + Dummy::kRecorderTakeTable +
		static_cast<uintptr_t>(slot) * Dummy::kRecorderTakeStride;

	uint32_t bytes = 0;
	if (!TryRead(record + Dummy::kRecorderTakeLength, bytes) || bytes < 4)
	{
		sprintf_s(g_status, "slot %d has nothing to play", slot + 1);
		return false;
	}

	const uint32_t frames = bytes / 4u;
	ClearAiFlags();

	bool ok = SetRecorderField(Dummy::kRecorderMode, Dummy::kRecorderModePlayback);
	ok = ok && SetRecorderField(Dummy::kRecorderSlot, static_cast<uint32_t>(slot));
	ok = ok && SetRecorderField(Dummy::kRecorderCursor, 0);
	ok = ok && SetRecorderField(Dummy::kRecorderStarted, 1);
	ok = ok && SetRecorderField(Dummy::kRecorderTake, static_cast<uint32_t>(record));
	ok = ok && SetRecorderField(Dummy::kRecorderLength, frames);
	ok = ok && SetRecorderField(Dummy::kRecorderCapacity, frames);
	ok = ok && SetRecorderField(Dummy::kRecorderLimit, 0);
	ok = ok && SetRecorderField(Dummy::kRecorderLiveInput, 0);
	ok = ok && SetRecorderField(Dummy::kRecorderOverran, 0);
	ok = ok && SetRecorderField(Dummy::kRecorderRunning, 1);

	if (!ok)
	{
		sprintf_s(g_status, "could not start slot %d", slot + 1);
		return false;
	}

	sprintf_s(g_status, "playing slot %d, %u frames", slot + 1, frames);
	return true;
}

void DummyScript::Stop()
{
	if (GetRecorderField(Dummy::kRecorderMode) != Dummy::kRecorderModePlayback)
		return;

	SetRecorderField(Dummy::kRecorderRunning, 0);
	SetRecorderField(Dummy::kRecorderMode, Dummy::kRecorderModeIdle);
	SetRecorderField(Dummy::kRecorderLiveInput, 0);
	sprintf_s(g_status, "stopped");
}

bool DummyScript::IsPlaying()
{
	if (GetRecorderField(Dummy::kRecorderMode) != Dummy::kRecorderModePlayback)
		return false;

	if (GetRecorderField(Dummy::kRecorderRunning) == 0)
		return false;

	return GetRecorderField(Dummy::kRecorderCursor) < GetRecorderField(Dummy::kRecorderLength);
}

int DummyScript::GetPlaybackFrame()
{
	return static_cast<int>(GetRecorderField(Dummy::kRecorderCursor));
}

void DummyScript::RefreshLibrary()
{
	const int p1 = PaletteOwner::CharaNumber(0);
	const int p2 = PaletteOwner::CharaNumber(1);

	if (p1 == g_scannedP1 && p2 == g_scannedP2)
		return;

	Rescan(p1, p2);
}

int DummyScript::GetLibraryCount()
{
	return g_libraryCount;
}

const char* DummyScript::GetLibraryLabel(int index)
{
	return (index >= 0 && index < g_libraryCount) ? g_library[index].label : "";
}

int DummyScript::GetLibraryChara(int index)
{
	return (index >= 0 && index < g_libraryCount) ? g_library[index].chara : -1;
}

const char* DummyScript::GetLibraryName(int index)
{
	return (index >= 0 && index < g_libraryCount) ? g_library[index].name : "";
}

bool DummyScript::LoadFromLibrary(int index, char* outText, int size)
{
	if (index < 0 || index >= g_libraryCount || outText == nullptr || size <= 0)
		return false;

	FILE* file = nullptr;
	if (fopen_s(&file, g_library[index].path, "r") != 0 || file == nullptr)
	{
		sprintf_s(g_status, "could not read %s", g_library[index].label);
		return false;
	}

	const size_t read = fread(outText, 1, static_cast<size_t>(size) - 1, file);
	outText[read] = '\0';
	fclose(file);
	sprintf_s(g_status, "loaded %s", g_library[index].label);
	return true;
}

bool DummyScript::Save(int player, const char* name, const char* text)
{
	if (name == nullptr || name[0] == '\0' || text == nullptr)
	{
		sprintf_s(g_status, "give the script a name first");
		return false;
	}

	const int chara = PaletteOwner::CharaNumber(player);
	const std::string folder = CharaFolder(chara);
	if (folder.empty())
	{
		sprintf_s(g_status, "no character on screen to save it under");
		return false;
	}

	CreateDirectoryTree(folder);
	const std::string path = folder + "\\" + name + ".txt";

	FILE* file = nullptr;
	if (fopen_s(&file, path.c_str(), "w") != 0 || file == nullptr)
	{
		sprintf_s(g_status, "could not write %s.txt", name);
		return false;
	}

	fputs(text, file);
	fclose(file);

	sprintf_s(g_status, "saved %s / %s", Characters::Name(chara), name);
	Rescan(PaletteOwner::CharaNumber(0), PaletteOwner::CharaNumber(1));
	return true;
}

bool DummyScript::DeleteFromLibrary(int index)
{
	if (index < 0 || index >= g_libraryCount)
		return false;

	if (DeleteFileA(g_library[index].path) == 0)
	{
		sprintf_s(g_status, "could not delete %s", g_library[index].label);
		return false;
	}

	sprintf_s(g_status, "deleted %s", g_library[index].label);
	Rescan(g_scannedP1, g_scannedP2);
	return true;
}

const char* DummyScript::GetStatus()
{
	return g_status;
}
