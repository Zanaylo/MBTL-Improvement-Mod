#include "Training/SaveStates/TrainingSaveStates.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Game/GameSound.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Palette/PaletteOwner.h"
#include "Training/BattleMap.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/GameState.h"
#include "Training/SaveStates/LeverRelease.h"
#include "Training/SaveStates/RecordingState.h"
#include "Training/SaveStates/SaveStateBlob.h"

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

namespace SaveOff = GameOffsets::SaveState;
namespace ObjOff = GameOffsets::Objects;

constexpr char kFolderRelative[] = "Training\\SaveStates";
constexpr uint32_t kMinHeapPointer = 0x10000u;
constexpr uint32_t kMaxPatterns = 8192u;
constexpr uint32_t kMaxFrames = 4096u;
constexpr int kHa6BankAnchorCount = 10;
constexpr uint32_t kMaxObjChildPointers = 256u;
constexpr int kNoSlot = -1;
constexpr ULONGLONG kPostLoadResetCooldownMs = 500;

struct FieldBinding
{
	uintptr_t objectOffset;
	uint32_t bufferOffset;
};

constexpr FieldBinding kSlotPointerFields[] = {
	{ 0x490, 0x0F8 },
	{ 0x494, 0x0FC },
	{ 0x498, 0x100 },
	{ 0x4A4, 0x104 },
	{ 0x4AC, 0x109 },
	{ 0x4B0, 0x10D },
	{ 0x4C4, 0x111 },
};

constexpr FieldBinding kDirectAssetFields[] = {
	{ SaveOff::kCharaAssetRef0, 0x147 },
	{ SaveOff::kCharaAssetAnchor, 0x14B },
	{ SaveOff::kCharaAssetRef2, 0x14F },
};

using SerializeBattleStateFn = int(__stdcall*)(int mode, uint8_t* buffer, int unused);
using DeserializeBattleStateFn = int(__stdcall*)(int mode, uint8_t* buffer, int unused);
using SerializeCharaFn = int(__fastcall*)(uint8_t* buffer, void* chara);
using SerializeBattleObjectFn = int(__fastcall*)(uint8_t* buffer, void* object);
using SerializeActiveObjectTableFn = int(__fastcall*)(void* table, void* unused, uint8_t* buffer);
using SerializeEffectListFn = int(__fastcall*)(void* list, void* unused, uint8_t* buffer);
using SerializeHitRecordFn = int(__fastcall*)(uint8_t* buffer, void* entry);
using SerializeTrackedSlotDataFn = int(__fastcall*)(void* slotData, void* unused, uint8_t* buffer);
using DeserializeHudOverlayFn = int(__stdcall*)(uint8_t* buffer);
using DeserializePaniManagerFn = int(__fastcall*)(void* manager, void* unused, uint8_t* buffer);
using DeserializePaniAnimeFn = int(__fastcall*)(void* anime, void* unused, uint8_t* buffer);
using CheckTrainingResetInputFn = int(__cdecl*)();
using ApplyDummySettingsFn = void(__fastcall*)(int side, int keepSlot);

struct SaveAnchors
{
	uint8_t* serialize = nullptr;
	uint8_t* deserialize = nullptr;
	uint8_t* serializeChara = nullptr;
	uint8_t* serializeBattleObject = nullptr;
	uint8_t* serializeActiveObjectTable = nullptr;
	uint8_t* serializeEffectList = nullptr;
	uint8_t* serializeHitRecord = nullptr;
	uint8_t* serializeTrackedSlotData = nullptr;
	uint8_t* deserializeHudOverlay = nullptr;
	uint8_t* deserializePaniManager = nullptr;
	uint8_t* deserializePaniAnime = nullptr;
	uint8_t* checkResetFn = nullptr;
	uint8_t* fetchPadByPlayerFn = nullptr;
	uint8_t* nativeBuffer = nullptr;
	uintptr_t activeFlag = 0;
	uintptr_t dirtyFlag = 0;
	uintptr_t requestField = 0;
	uintptr_t trainingPlayerGlobal = 0;
	uintptr_t commonObj = 0;
	uintptr_t effectArrayBase = 0;
	uint32_t effectArrayStride = 0;
	uint32_t effectArrayCount = 0;
	uintptr_t hudOverlaySlots = 0;
	bool relocationReady = false;
};

struct CaptureState
{
	bool active = false;
	uint8_t* base = nullptr;
	size_t maxBytes = 0;
	uintptr_t gameBase = 0;
	uintptr_t gameEnd = 0;
	uintptr_t charaBase = 0;
	uint32_t charaStride = 0;
	uintptr_t effectBase = 0;
	uint32_t effectStride = 0;
	uint32_t effectCount = 0;
	uintptr_t commonObj = 0;
	SaveStateBlob::Anchors anchors = {};
	std::vector<SaveStateBlob::Relocation> relocations;
	int unresolvedHeapPointers = 0;
	const void* lastBattleObject = nullptr;
	const uint8_t* lastBattleObjectEnd = nullptr;
};

struct SlotEntry
{
	bool hasDiskFile = false;
	bool hasDiskSnapshot = false;
	bool hasSessionData = false;
	uint64_t sessionId = 0;
	SaveStateBlob::Snapshot diskSnapshot;
	std::vector<uint8_t> sessionData;
	RecordingState recording;
};

struct SaveJob
{
	int p1 = -1;
	int p2 = -1;
	int slot = 0;
	SaveStateBlob::Snapshot snapshot;
};

struct ScanJob
{
	uint64_t sessionId = 0;
	int p1 = -1;
	int p2 = -1;
	uint32_t buildStamp = 0;
};

SaveAnchors g_anchors;
SerializeBattleStateFn g_serializeOriginal = nullptr;
SerializeCharaFn g_serializeCharaOriginal = nullptr;
SerializeBattleObjectFn g_serializeObjectOriginal = nullptr;
SerializeActiveObjectTableFn g_serializeActiveObjectTableOriginal = nullptr;
SerializeEffectListFn g_serializeEffectListOriginal = nullptr;
SerializeHitRecordFn g_serializeHitRecordOriginal = nullptr;
SerializeTrackedSlotDataFn g_serializeTrackedSlotDataOriginal = nullptr;
DeserializeHudOverlayFn g_deserializeHudOverlayOriginal = nullptr;
DeserializePaniManagerFn g_deserializePaniManagerOriginal = nullptr;
DeserializePaniAnimeFn g_deserializePaniAnimeOriginal = nullptr;
CheckTrainingResetInputFn g_resetInputOriginal = nullptr;
ApplyDummySettingsFn g_applyDummySettingsOriginal = nullptr;

bool g_installed = false;
bool g_hooksEnabled = true;
char g_status[160] = "not initialized";

std::atomic<int> g_selectedSlot{ 0 };
std::atomic<uint32_t> g_slotPresentMask{ 0 };
std::atomic<int> g_pendingAutoActivateSlot{ kNoSlot };
std::atomic<int> g_pendingSaveSlot{ kNoSlot };
std::atomic<int> g_pendingLoadSlot{ kNoSlot };
std::atomic<ULONGLONG> g_resetSuppressUntil{ 0 };
std::atomic<int> g_shortcutDirection{ 0 };

LeverRelease g_leverRelease;
bool g_nativeLoadRunning = false;

CaptureState g_capture;
thread_local uint32_t t_activePaniOwner = 0;

std::mutex g_mutex;
int g_matchP1 = -1;
int g_matchP2 = -1;
SaveStateBlob::Anchors g_matchAnchors = {};
uint64_t g_sessionId = 0;
bool g_matchScanDone = false;
bool g_userTouchedSlot = false;
SlotEntry g_slots[TrainingSaveStates::kSlotCount];
RecordingState g_nativeRecording;

std::mutex g_ioMutex;
std::condition_variable g_ioCv;
std::vector<SaveJob> g_saveQueue;
bool g_hasPendingScan = false;
ScanJob g_pendingScan = {};
bool g_ioWorkerStarted = false;

bool ValidSlot(int slot)
{
	return slot >= 0 && slot < TrainingSaveStates::kSlotCount;
}

uint32_t ReadDwordOrZero(uintptr_t address)
{
	uint32_t value = 0;
	TryRead(address, value);
	return value;
}

void WriteFlag(uintptr_t flag, uint32_t value)
{
	if (flag != 0)
		TryWrite(flag, value);
}

void UpdateSlotMaskLocked()
{
	uint32_t mask = 0;
	for (int i = 0; i < TrainingSaveStates::kSlotCount; ++i)
	{
		if (g_slots[i].hasSessionData || g_slots[i].hasDiskFile)
			mask |= 1u << i;
	}
	g_slotPresentMask.store(mask, std::memory_order_release);
}

bool CaptureLiveAnchors(SaveStateBlob::Anchors& out)
{
	std::memset(&out, 0, sizeof(out));

	const BattleAddresses& battle = BattleMap::Addresses();
	if (battle.charaArray == 0 || battle.charaStride == 0 || g_anchors.commonObj == 0)
		return false;

	const uintptr_t chara0 = battle.charaArray;
	const uintptr_t chara1 = chara0 + battle.charaStride;
	const uintptr_t chara2 = chara0 + static_cast<uintptr_t>(battle.charaStride) * 2u;
	const uintptr_t chara3 = chara0 + static_cast<uintptr_t>(battle.charaStride) * 3u;
	const uintptr_t common = g_anchors.commonObj;

	out.ptrs[0] = ReadDwordOrZero(chara0 + SaveOff::kCharaAssetAnchor);
	out.ptrs[1] = ReadDwordOrZero(chara1 + SaveOff::kCharaAssetAnchor);
	out.ptrs[2] = ReadDwordOrZero(common + SaveOff::kCharaAssetAnchor);
	out.ptrs[3] = ReadDwordOrZero(chara2 + SaveOff::kCharaAssetAnchor);
	out.ptrs[4] = ReadDwordOrZero(chara3 + SaveOff::kCharaAssetAnchor);
	out.ptrs[5] = ReadDwordOrZero(chara0 + SaveOff::kCharaAssetRef2);
	out.ptrs[6] = ReadDwordOrZero(chara1 + SaveOff::kCharaAssetRef2);
	out.ptrs[7] = ReadDwordOrZero(common + SaveOff::kCharaAssetRef2);
	out.ptrs[8] = ReadDwordOrZero(chara2 + SaveOff::kCharaAssetRef2);
	out.ptrs[9] = ReadDwordOrZero(chara3 + SaveOff::kCharaAssetRef2);
	out.ptrs[10] = ReadDwordOrZero(chara2 + SaveOff::kCharaSubObjAsset);
	out.ptrs[11] = ReadDwordOrZero(chara3 + SaveOff::kCharaSubObjAsset);
	out.ptrs[12] = ReadDwordOrZero(chara0 + SaveOff::kCharaSubObjAsset);
	out.ptrs[13] = ReadDwordOrZero(chara1 + SaveOff::kCharaSubObjAsset);
	out.ptrs[14] = ReadDwordOrZero(common + SaveOff::kCharaSubObjAsset);

	return out.ptrs[0] >= kMinHeapPointer && out.ptrs[1] >= kMinHeapPointer &&
		out.ptrs[12] >= kMinHeapPointer && out.ptrs[13] >= kMinHeapPointer &&
		out.ptrs[14] >= kMinHeapPointer;
}

bool QuickAnchorsMatchLocked(int p1, int p2)
{
	if (p1 != g_matchP1 || p2 != g_matchP2)
		return false;

	const BattleAddresses& battle = BattleMap::Addresses();
	const uintptr_t chara0 = battle.charaArray;
	const uintptr_t chara1 = chara0 + battle.charaStride;
	const uintptr_t chara2 = chara0 + static_cast<uintptr_t>(battle.charaStride) * 2u;
	const uintptr_t chara3 = chara0 + static_cast<uintptr_t>(battle.charaStride) * 3u;

	return ReadDwordOrZero(chara0 + SaveOff::kCharaAssetAnchor) == g_matchAnchors.ptrs[0] &&
		ReadDwordOrZero(chara1 + SaveOff::kCharaAssetAnchor) == g_matchAnchors.ptrs[1] &&
		ReadDwordOrZero(chara2 + SaveOff::kCharaAssetAnchor) == g_matchAnchors.ptrs[3] &&
		ReadDwordOrZero(chara3 + SaveOff::kCharaAssetAnchor) == g_matchAnchors.ptrs[4] &&
		ReadDwordOrZero(chara0 + SaveOff::kCharaSubObjAsset) == g_matchAnchors.ptrs[12] &&
		ReadDwordOrZero(chara1 + SaveOff::kCharaSubObjAsset) == g_matchAnchors.ptrs[13];
}

bool AnchorsChanged(const SaveStateBlob::Anchors& a, const SaveStateBlob::Anchors& b)
{
	return a.ptrs[0] != b.ptrs[0] || a.ptrs[1] != b.ptrs[1] ||
		a.ptrs[3] != b.ptrs[3] || a.ptrs[4] != b.ptrs[4] ||
		a.ptrs[12] != b.ptrs[12] || a.ptrs[13] != b.ptrs[13] || a.ptrs[14] != b.ptrs[14];
}

bool LiveHudOverlaySlotsReady()
{
	if (g_anchors.hudOverlaySlots == 0)
		return false;

	for (int i = 0; i < SaveOff::kHudOverlaySlotCount; ++i)
	{
		if (ReadDwordOrZero(g_anchors.hudOverlaySlots + static_cast<uintptr_t>(i) * 4u) < kMinHeapPointer)
			return false;
	}

	return true;
}

int FindAnchorIndex(const SaveStateBlob::Anchors& anchors, uint32_t value)
{
	if (value < kMinHeapPointer)
		return -1;

	for (int i = 0; i < SaveStateBlob::kAssetAnchorCount; ++i)
	{
		if (anchors.ptrs[i] == value)
			return i;
	}

	return -1;
}

bool ScanDwordRange(uintptr_t begin, uint32_t count, uint32_t target, uint32_t& outIndex)
{
	__try
	{
		const auto* const ptrs = reinterpret_cast<const uint32_t*>(begin);
		for (uint32_t i = 0; i < count; ++i)
		{
			if (ptrs[i] == target)
			{
				outIndex = i;
				return true;
			}
		}
		return false;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

bool ScanFrameInPatternArray(uintptr_t patBegin, uint32_t patCount, uint32_t targetFramePtr,
	uint32_t hintFrame, uint32_t& outPatternIndex, uint32_t& outFrameIndex)
{
	__try
	{
		const auto* const pats = reinterpret_cast<const uint32_t*>(patBegin);
		for (uint32_t p = 0; p < patCount; ++p)
		{
			const uint32_t patPtr = pats[p];
			if (patPtr < kMinHeapPointer)
				continue;

			const uint32_t fBegin = *reinterpret_cast<const uint32_t*>(patPtr + SaveOff::kHa6PatternFramesBegin);
			const uint32_t fEnd = *reinterpret_cast<const uint32_t*>(patPtr + SaveOff::kHa6PatternFramesEnd);
			if (fBegin < kMinHeapPointer || fEnd <= fBegin)
				continue;

			const uint32_t fCount = (fEnd - fBegin) >> 2;
			if (fCount > kMaxFrames)
				continue;

			const auto* const frames = reinterpret_cast<const uint32_t*>(fBegin);
			if (hintFrame < fCount && frames[hintFrame] == targetFramePtr)
			{
				outPatternIndex = p;
				outFrameIndex = hintFrame;
				return true;
			}

			for (uint32_t f = 0; f < fCount; ++f)
			{
				if (frames[f] == targetFramePtr)
				{
					outPatternIndex = p;
					outFrameIndex = f;
					return true;
				}
			}
		}
		return false;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

uint32_t ResolveHa6Pattern(uint32_t bankPtr, uint32_t patternIndex)
{
	if (bankPtr < kMinHeapPointer)
		return 0;

	__try
	{
		const uint32_t root = *reinterpret_cast<const uint32_t*>(bankPtr);
		if (root < kMinHeapPointer)
			return 0;

		const uint32_t begin = *reinterpret_cast<const uint32_t*>(root + SaveOff::kHa6RootPatternsBegin);
		const uint32_t end = *reinterpret_cast<const uint32_t*>(root + SaveOff::kHa6RootPatternsEnd);
		if (begin < kMinHeapPointer || end <= begin)
			return 0;

		const uint32_t count = (end - begin) >> 2;
		if (patternIndex >= count || count > kMaxPatterns)
			return 0;

		return reinterpret_cast<const uint32_t*>(begin)[patternIndex];
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 0;
	}
}

uint32_t ResolveHa6Frame(uint32_t bankPtr, uint32_t patternIndex, uint32_t frameIndex)
{
	const uint32_t patternPtr = ResolveHa6Pattern(bankPtr, patternIndex);
	if (patternPtr < kMinHeapPointer)
		return 0;

	__try
	{
		const uint32_t begin = *reinterpret_cast<const uint32_t*>(patternPtr + SaveOff::kHa6PatternFramesBegin);
		const uint32_t end = *reinterpret_cast<const uint32_t*>(patternPtr + SaveOff::kHa6PatternFramesEnd);
		if (begin < kMinHeapPointer || end <= begin)
			return 0;

		const uint32_t count = (end - begin) >> 2;
		if (frameIndex >= count || count > kMaxFrames)
			return 0;

		return reinterpret_cast<const uint32_t*>(begin)[frameIndex];
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 0;
	}
}

uint32_t ResolveHa6FrameExtra(uint32_t bankPtr, uint32_t patternIndex, uint32_t frameIndex)
{
	const uint32_t framePtr = ResolveHa6Frame(bankPtr, patternIndex, frameIndex);
	if (framePtr < kMinHeapPointer)
		return 0;

	return ReadDwordOrZero(framePtr + SaveOff::kHa6FrameExtra);
}

const SaveStateBlob::BankResolver kLiveBankResolver = {
	&ResolveHa6Pattern,
	&ResolveHa6Frame,
	&ResolveHa6FrameExtra,
};

bool FindPatternInBank(uint32_t bankPtr, uint32_t targetPatternPtr, uint32_t hintPattern, uint32_t& outPatternIndex)
{
	if (ResolveHa6Pattern(bankPtr, hintPattern) == targetPatternPtr)
	{
		outPatternIndex = hintPattern;
		return true;
	}

	const uint32_t root = ReadDwordOrZero(bankPtr);
	if (root < kMinHeapPointer)
		return false;

	const uint32_t begin = ReadDwordOrZero(root + SaveOff::kHa6RootPatternsBegin);
	const uint32_t end = ReadDwordOrZero(root + SaveOff::kHa6RootPatternsEnd);
	if (begin < kMinHeapPointer || end <= begin)
		return false;

	const uint32_t count = (end - begin) >> 2;
	if (count > kMaxPatterns)
		return false;

	return ScanDwordRange(begin, count, targetPatternPtr, outPatternIndex);
}

bool FindFrameInPattern(uint32_t patternPtr, uint32_t targetFramePtr, uint32_t hintFrame, uint32_t& outFrameIndex)
{
	const uint32_t begin = ReadDwordOrZero(patternPtr + SaveOff::kHa6PatternFramesBegin);
	const uint32_t end = ReadDwordOrZero(patternPtr + SaveOff::kHa6PatternFramesEnd);
	if (begin < kMinHeapPointer || end <= begin)
		return false;

	const uint32_t count = (end - begin) >> 2;
	if (count > kMaxFrames)
		return false;

	if (hintFrame < count && ReadDwordOrZero(begin + hintFrame * 4u) == targetFramePtr)
	{
		outFrameIndex = hintFrame;
		return true;
	}

	return ScanDwordRange(begin, count, targetFramePtr, outFrameIndex);
}

bool FindFrameInBank(uint32_t bankPtr, uint32_t targetFramePtr, uint32_t hintPattern, uint32_t hintFrame,
	uint32_t& outPatternIndex, uint32_t& outFrameIndex)
{
	if (ResolveHa6Frame(bankPtr, hintPattern, hintFrame) == targetFramePtr)
	{
		outPatternIndex = hintPattern;
		outFrameIndex = hintFrame;
		return true;
	}

	const uint32_t hintPatPtr = ResolveHa6Pattern(bankPtr, hintPattern);
	if (hintPatPtr >= kMinHeapPointer && FindFrameInPattern(hintPatPtr, targetFramePtr, hintFrame, outFrameIndex))
	{
		outPatternIndex = hintPattern;
		return true;
	}

	const uint32_t root = ReadDwordOrZero(bankPtr);
	if (root < kMinHeapPointer)
		return false;

	const uint32_t begin = ReadDwordOrZero(root + SaveOff::kHa6RootPatternsBegin);
	const uint32_t end = ReadDwordOrZero(root + SaveOff::kHa6RootPatternsEnd);
	if (begin < kMinHeapPointer || end <= begin)
		return false;

	const uint32_t count = (end - begin) >> 2;
	if (count > kMaxPatterns)
		return false;

	return ScanFrameInPatternArray(begin, count, targetFramePtr, hintFrame, outPatternIndex, outFrameIndex);
}

bool ScanFrameExtraInBank(uint32_t bankPtr, uint32_t targetExtraPtr,
	uint32_t& outPatternIndex, uint32_t& outFrameIndex)
{
	if (bankPtr < kMinHeapPointer || targetExtraPtr < kMinHeapPointer)
		return false;

	__try
	{
		const uint32_t root = *reinterpret_cast<const uint32_t*>(bankPtr);
		if (root < kMinHeapPointer)
			return false;

		const uint32_t patBegin = *reinterpret_cast<const uint32_t*>(root + SaveOff::kHa6RootPatternsBegin);
		const uint32_t patEnd = *reinterpret_cast<const uint32_t*>(root + SaveOff::kHa6RootPatternsEnd);
		if (patBegin < kMinHeapPointer || patEnd <= patBegin)
			return false;

		const uint32_t patCount = (patEnd - patBegin) >> 2;
		if (patCount > kMaxPatterns)
			return false;

		const auto* const pats = reinterpret_cast<const uint32_t*>(patBegin);
		for (uint32_t p = 0; p < patCount; ++p)
		{
			const uint32_t patPtr = pats[p];
			if (patPtr < kMinHeapPointer)
				continue;

			const uint32_t fBegin = *reinterpret_cast<const uint32_t*>(patPtr + SaveOff::kHa6PatternFramesBegin);
			const uint32_t fEnd = *reinterpret_cast<const uint32_t*>(patPtr + SaveOff::kHa6PatternFramesEnd);
			if (fBegin < kMinHeapPointer || fEnd <= fBegin)
				continue;

			const uint32_t fCount = (fEnd - fBegin) >> 2;
			if (fCount > kMaxFrames)
				continue;

			const auto* const frames = reinterpret_cast<const uint32_t*>(fBegin);
			for (uint32_t f = 0; f < fCount; ++f)
			{
				const uint32_t framePtr = frames[f];
				if (framePtr < kMinHeapPointer)
					continue;

				if (*reinterpret_cast<const uint32_t*>(framePtr + SaveOff::kHa6FrameExtra) == targetExtraPtr)
				{
					outPatternIndex = p;
					outFrameIndex = f;
					return true;
				}
			}
		}

		return false;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

bool IsAlignedSlotPointer(uint32_t value)
{
	if (value == g_capture.commonObj)
		return true;

	if (g_capture.charaBase != 0 && g_capture.charaStride != 0)
	{
		const uintptr_t charaEnd = g_capture.charaBase +
			static_cast<uintptr_t>(ObjOff::kCharaSlots) * g_capture.charaStride;

		if (value >= g_capture.charaBase && value < charaEnd &&
			(value - g_capture.charaBase) % g_capture.charaStride == 0)
		{
			return true;
		}
	}

	if (g_capture.effectBase != 0 && g_capture.effectStride != 0 && g_capture.effectCount != 0)
	{
		const uintptr_t effectEnd = g_capture.effectBase +
			static_cast<uintptr_t>(g_capture.effectCount) * g_capture.effectStride;

		if (value >= g_capture.effectBase && value < effectEnd &&
			(value - g_capture.effectBase) % g_capture.effectStride == 0)
		{
			return true;
		}
	}

	return false;
}

std::string SlotFilePath(int p1, int p2, int slot)
{
	char name[96] = {};
	sprintf_s(name, "%s\\c%03d_c%03d_slot%02d.mbtlstate", kFolderRelative, p1, p2, slot + 1);
	return GetModRootPath(name);
}

bool WriteFileAtomic(const std::string& path, const std::vector<uint8_t>& bytes)
{
	CreateDirectoryTree(GetModRootPath(kFolderRelative));

	const std::string tempPath = path + ".tmp";
	std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
	if (!out.is_open())
		return false;

	out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	out.flush();

	if (!out.good())
	{
		out.close();
		DeleteFileA(tempPath.c_str());
		return false;
	}

	out.close();

	if (!MoveFileExA(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		DeleteFileA(tempPath.c_str());
		return false;
	}

	return true;
}

bool ReadFileBytes(const std::string& path, std::vector<uint8_t>& outBytes)
{
	std::ifstream in(path, std::ios::binary | std::ios::ate);
	if (!in.is_open())
		return false;

	const std::streamoff length = in.tellg();
	if (length <= 0 || length > 2 * 1024 * 1024)
		return false;

	in.seekg(0, std::ios::beg);
	outBytes.resize(static_cast<size_t>(length));
	in.read(reinterpret_cast<char*>(outBytes.data()), length);
	return in.good();
}

bool ReadValidSnapshotFromDisk(int p1, int p2, int slot, uint32_t expectedStamp,
	SaveStateBlob::Snapshot& outSnapshot)
{
	std::vector<uint8_t> rawFile;
	if (!ReadFileBytes(SlotFilePath(p1, p2, slot), rawFile))
		return false;

	if (!SaveStateBlob::DeserializeFile(rawFile.data(), rawFile.size(), outSnapshot))
		return false;

	return outSnapshot.buildStamp == expectedStamp &&
		outSnapshot.p1Chara == p1 &&
		outSnapshot.p2Chara == p2 &&
		(outSnapshot.flags & SaveStateBlob::kFlagUnresolvedHeapPointer) == 0;
}

void QueueSaveJob(SaveJob&& job)
{
	{
		std::lock_guard<std::mutex> lock(g_ioMutex);
		bool replaced = false;
		for (SaveJob& existing : g_saveQueue)
		{
			if (existing.p1 == job.p1 && existing.p2 == job.p2 && existing.slot == job.slot)
			{
				existing.snapshot = std::move(job.snapshot);
				replaced = true;
				break;
			}
		}

		if (!replaced)
			g_saveQueue.push_back(std::move(job));
	}

	g_ioCv.notify_one();
}

void CancelPendingSaveJob(int p1, int p2, int slot)
{
	std::lock_guard<std::mutex> lock(g_ioMutex);
	for (auto it = g_saveQueue.begin(); it != g_saveQueue.end();)
	{
		if (it->p1 == p1 && it->p2 == p2 && it->slot == slot)
			it = g_saveQueue.erase(it);
		else
			++it;
	}
}

void QueueScanJob(const ScanJob& job)
{
	{
		std::lock_guard<std::mutex> lock(g_ioMutex);
		g_pendingScan = job;
		g_hasPendingScan = true;
	}

	g_ioCv.notify_one();
}

void ProcessSaveJob(const SaveJob& job)
{
	std::vector<uint8_t> diskBytes;
	const bool ok = SaveStateBlob::SerializeFile(job.snapshot, diskBytes) &&
		WriteFileAtomic(SlotFilePath(job.p1, job.p2, job.slot), diskBytes);

	if (!ok)
	{
		LOG("TrainingSaveStates: async disk write failed for slot %d (p1=%d p2=%d)",
			job.slot + 1, job.p1, job.p2);
	}
}

void ProcessScanJob(const ScanJob& scan)
{
	SaveStateBlob::Snapshot snapshots[TrainingSaveStates::kSlotCount];
	bool valid[TrainingSaveStates::kSlotCount] = {};

	for (int i = 0; i < TrainingSaveStates::kSlotCount; ++i)
	{
		if (ReadValidSnapshotFromDisk(scan.p1, scan.p2, i, scan.buildStamp, snapshots[i]))
			valid[i] = true;
	}

	std::lock_guard<std::mutex> lock(g_mutex);
	if (g_sessionId != scan.sessionId)
		return;

	for (int i = 0; i < TrainingSaveStates::kSlotCount; ++i)
	{
		if (!valid[i] || g_slots[i].hasSessionData)
			continue;

		g_slots[i].hasDiskFile = true;
		g_slots[i].hasDiskSnapshot = true;
		g_slots[i].diskSnapshot = std::move(snapshots[i]);
	}

	g_matchScanDone = true;
	UpdateSlotMaskLocked();

	if (!g_userTouchedSlot)
	{
		int initialSlot = kNoSlot;
		for (int i = 0; i < TrainingSaveStates::kSlotCount; ++i)
		{
			if (g_slots[i].hasSessionData || g_slots[i].hasDiskFile)
			{
				initialSlot = i;
				break;
			}
		}

		g_selectedSlot.store(initialSlot >= 0 ? initialSlot : 0, std::memory_order_release);
		if (initialSlot >= 0)
			g_pendingAutoActivateSlot.store(initialSlot, std::memory_order_release);
	}
}

void IoWorkerLoop()
{
	for (;;)
	{
		SaveJob saveJob;
		bool hasSave = false;
		ScanJob scanJob;
		bool hasScan = false;

		{
			std::unique_lock<std::mutex> lock(g_ioMutex);
			g_ioCv.wait(lock, []() { return !g_saveQueue.empty() || g_hasPendingScan; });

			if (!g_saveQueue.empty())
			{
				saveJob = std::move(g_saveQueue.front());
				g_saveQueue.erase(g_saveQueue.begin());
				hasSave = true;
			}
			else if (g_hasPendingScan)
			{
				scanJob = g_pendingScan;
				g_hasPendingScan = false;
				hasScan = true;
			}
		}

		if (hasSave)
			ProcessSaveJob(saveJob);
		else if (hasScan)
			ProcessScanJob(scanJob);
	}
}

void EnsureIoWorkerStarted()
{
	std::lock_guard<std::mutex> lock(g_ioMutex);
	if (g_ioWorkerStarted)
		return;

	g_ioWorkerStarted = true;
	std::thread(IoWorkerLoop).detach();
}

uint32_t ReadPaniManagerLiveOwner(const void* mgr)
{
	if (mgr == nullptr)
		return 0;

	__try
	{
		const auto* const bytes = static_cast<const uint8_t*>(mgr);
		const uintptr_t begin = *reinterpret_cast<const uint32_t*>(bytes + 4);
		const uintptr_t end = *reinterpret_cast<const uint32_t*>(bytes + 8);
		if (begin < kMinHeapPointer || end <= begin)
			return 0;

		const uint32_t count = static_cast<uint32_t>((end - begin) >> 2);
		const uint32_t limit = count < 256u ? count : 256u;
		const auto* const items = reinterpret_cast<const uint32_t*>(begin);

		for (uint32_t i = 0; i < limit; ++i)
		{
			const uint32_t anime = items[i];
			if (anime < kMinHeapPointer)
				continue;

			const uint32_t owner = *reinterpret_cast<const uint32_t*>(anime + 4);
			if (owner >= kMinHeapPointer)
				return owner;
		}
		return 0;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 0;
	}
}

bool IsNativeSave(const uint8_t* buffer)
{
	return g_anchors.nativeBuffer != nullptr && buffer >= g_anchors.nativeBuffer &&
		buffer < g_anchors.nativeBuffer + SaveOff::kBufferSize;
}

int __stdcall HookedDeserializeHudOverlay(uint8_t* buffer)
{
	if (IsNativeSave(buffer))
		g_nativeLoadRunning = true;

	if (buffer != nullptr && g_anchors.hudOverlaySlots != 0)
	{
		for (int i = 0; i < SaveOff::kHudOverlaySlotCount; ++i)
		{
			const uint32_t off = SaveOff::kHudOverlayBufOffset + static_cast<uint32_t>(i) * 4u;
			const uint32_t saved = SaveStateBlob::ReadBe32(buffer + off);
			if (saved == 0)
				continue;

			const uint32_t live = ReadDwordOrZero(g_anchors.hudOverlaySlots + static_cast<uintptr_t>(i) * 4u);
			if (live >= kMinHeapPointer && saved != live)
				SaveStateBlob::WriteBe32(buffer + off, live);
		}
	}

	return g_deserializeHudOverlayOriginal(buffer);
}

int __fastcall HookedDeserializePaniManager(void* manager, void* unused, uint8_t* buffer)
{
	const uint32_t prevOwner = t_activePaniOwner;
	const uint32_t liveOwner = ReadPaniManagerLiveOwner(manager);
	if (liveOwner >= kMinHeapPointer)
		t_activePaniOwner = liveOwner;

	const int ret = g_deserializePaniManagerOriginal(manager, unused, buffer);
	t_activePaniOwner = prevOwner;
	return ret;
}

int __fastcall HookedDeserializePaniAnime(void* anime, void* unused, uint8_t* buffer)
{
	uint32_t liveOwner = 0;
	if (anime != nullptr)
		TryRead(reinterpret_cast<uintptr_t>(anime) + 4u, liveOwner);

	if (liveOwner < kMinHeapPointer)
		liveOwner = t_activePaniOwner;

	const int ret = g_deserializePaniAnimeOriginal(anime, unused, buffer);

	if (anime != nullptr && liveOwner >= kMinHeapPointer)
	{
		uint32_t writtenOwner = 0;
		const uintptr_t ownerAddr = reinterpret_cast<uintptr_t>(anime) + 4u;
		if (TryRead(ownerAddr, writtenOwner) && writtenOwner != 0 && writtenOwner != liveOwner)
			TryWrite(ownerAddr, liveOwner);
	}

	return ret;
}

bool LoadSlotBytes(int slot, std::vector<uint8_t>& outBytes, bool& outFromDisk)
{
	outFromDisk = false;
	int p1 = -1;
	int p2 = -1;
	uint64_t sessionId = 0;
	bool needFallbackRead = false;
	SaveStateBlob::Snapshot snapshot;
	bool hasSnapshot = false;

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		const SlotEntry& entry = g_slots[slot];

		if (entry.hasSessionData && entry.sessionId == g_sessionId && !entry.sessionData.empty())
		{
			outBytes = entry.sessionData;
			return true;
		}

		p1 = g_matchP1;
		p2 = g_matchP2;
		sessionId = g_sessionId;

		if (entry.hasDiskSnapshot)
		{
			snapshot = entry.diskSnapshot;
			hasSnapshot = true;
			outFromDisk = true;
		}
		else if (!g_matchScanDone && p1 >= 0 && p2 >= 0)
		{
			needFallbackRead = true;
			outFromDisk = true;
		}
		else
		{
			return false;
		}
	}

	if (needFallbackRead)
	{
		if (!ReadValidSnapshotFromDisk(p1, p2, slot, ImageScanner::TimeDateStamp(), snapshot))
			return false;
		hasSnapshot = true;
	}

	if (!hasSnapshot || !g_anchors.relocationReady)
		return false;

	SaveStateBlob::Anchors liveAnchors = {};
	if (!CaptureLiveAnchors(liveAnchors))
	{
		LOG("TrainingSaveStates: live anchors not ready for slot %d", slot + 1);
		return false;
	}

	if (!LiveHudOverlaySlotsReady())
	{
		LOG("TrainingSaveStates: live hud overlay slots not ready for slot %d", slot + 1);
		return false;
	}

	char error[160] = {};
	if (!SaveStateBlob::Relocate(snapshot, GetGameBaseAddress(), liveAnchors, kLiveBankResolver,
		outBytes, error, sizeof(error)))
	{
		LOG("TrainingSaveStates: slot %d relocation refused: %s", slot + 1, error);
		return false;
	}

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (g_sessionId == sessionId && g_matchP1 == p1 && g_matchP2 == p2)
		{
			SlotEntry& entry = g_slots[slot];
			entry.hasDiskFile = true;
			entry.hasSessionData = true;
			entry.sessionId = g_sessionId;
			entry.sessionData = outBytes;
			UpdateSlotMaskLocked();
		}
	}

	return true;
}

bool ActivateSlotIntoNativeBuffer(int slot, bool clearValidOnMiss = true)
{
	if (!ValidSlot(slot))
		return false;

	std::vector<uint8_t> prepared;
	bool fromDisk = false;

	if (!LoadSlotBytes(slot, prepared, fromDisk))
	{
		if (clearValidOnMiss)
			WriteFlag(g_anchors.activeFlag, 0);
		return false;
	}

	if (prepared.empty() || prepared.size() > SaveOff::kBufferSize)
		return false;

	if (!TryWriteMemory(g_anchors.nativeBuffer, prepared.data(), prepared.size()))
		return false;

	WriteFlag(g_anchors.activeFlag, 1);

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		g_nativeRecording = g_slots[slot].recording;
	}

	if (fromDisk)
	{
		LOG("TrainingSaveStates: preloaded slot %d from disk (%u bytes)",
			slot + 1, static_cast<unsigned>(prepared.size()));
	}

	return true;
}

void StartNewMatchLocked(int p1, int p2, const SaveStateBlob::Anchors& anchors, ScanJob& outScan)
{
	g_matchP1 = p1;
	g_matchP2 = p2;
	g_matchAnchors = anchors;
	++g_sessionId;
	g_matchScanDone = false;
	g_userTouchedSlot = false;
	g_pendingAutoActivateSlot.store(kNoSlot, std::memory_order_release);

	for (int i = 0; i < TrainingSaveStates::kSlotCount; ++i)
	{
		g_slots[i].hasDiskFile = false;
		g_slots[i].hasDiskSnapshot = false;
		g_slots[i].hasSessionData = false;
		g_slots[i].sessionId = 0;
		g_slots[i].diskSnapshot = {};
		g_slots[i].sessionData.clear();
		g_slots[i].recording = {};
	}

	g_selectedSlot.store(0, std::memory_order_release);
	UpdateSlotMaskLocked();

	outScan.sessionId = g_sessionId;
	outScan.p1 = p1;
	outScan.p2 = p2;
	outScan.buildStamp = ImageScanner::TimeDateStamp();
}

bool SyncMatchFast()
{
	const int p1 = PaletteOwner::CharaNumber(0);
	const int p2 = PaletteOwner::CharaNumber(1);
	if (p1 < 0 || p2 < 0)
		return false;

	ScanJob scanJob = {};
	bool shouldQueueScan = false;

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (QuickAnchorsMatchLocked(p1, p2))
			return true;

		SaveStateBlob::Anchors anchors = {};
		if (!CaptureLiveAnchors(anchors))
			return false;

		if (p1 != g_matchP1 || p2 != g_matchP2 || AnchorsChanged(anchors, g_matchAnchors))
		{
			StartNewMatchLocked(p1, p2, anchors, scanJob);
			shouldQueueScan = g_anchors.relocationReady;
			if (!shouldQueueScan)
				g_matchScanDone = true;
		}
	}

	if (shouldQueueScan)
		QueueScanJob(scanJob);

	return true;
}

bool RequestNative(uint32_t request)
{
	uint32_t pending = SaveOff::kRequestNone;
	if (!TryRead(g_anchors.requestField, pending) || pending != SaveOff::kRequestNone)
		return false;

	WriteFlag(g_anchors.requestField, request);
	WriteFlag(g_anchors.dirtyFlag, 1);
	return true;
}

bool ExecuteSaveNow(int slot)
{
	if (!TrainingSaveStates::IsAvailable() || !ValidSlot(slot))
		return false;

	SyncMatchFast();

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		g_userTouchedSlot = true;
		g_pendingAutoActivateSlot.store(kNoSlot, std::memory_order_release);
	}

	g_selectedSlot.store(slot, std::memory_order_release);

	if (RequestNative(SaveOff::kRequestSave))
		return true;

	LOG("TrainingSaveStates: slot %d not saved, the game is still busy with another save or load", slot + 1);
	return false;
}

bool ExecuteLoadNow(int slot)
{
	if (!TrainingSaveStates::IsAvailable() || !ValidSlot(slot))
		return false;

	SyncMatchFast();

	if (!ActivateSlotIntoNativeBuffer(slot, false))
	{
		LOG("TrainingSaveStates: slot %d not loaded, no valid snapshot available", slot + 1);
		return false;
	}

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		g_userTouchedSlot = true;
		g_pendingAutoActivateSlot.store(kNoSlot, std::memory_order_release);
	}

	g_selectedSlot.store(slot, std::memory_order_release);

	// The game's own load step in scene 1 also re-applies the dummy settings and the recorder after deserializing.
	if (!RequestNative(SaveOff::kRequestLoad))
	{
		LOG("TrainingSaveStates: slot %d not loaded, the game is still busy with another save or load", slot + 1);
		return false;
	}

	g_resetSuppressUntil.store(GetTickCount64() + kPostLoadResetCooldownMs, std::memory_order_release);
	LOG("TrainingSaveStates: loading slot %d", slot + 1);
	return true;
}

void RecordGamePointer(uint32_t blobOffset, uint32_t raw, SaveStateBlob::RelocKind kind, const char* context)
{
	if (raw == 0)
		return;

	if (raw >= g_capture.gameBase && raw < g_capture.gameEnd)
	{
		g_capture.relocations.push_back({ blobOffset,
			static_cast<uint32_t>(kind),
			static_cast<uint32_t>(raw - g_capture.gameBase), 0, 0 });
		return;
	}

	if (raw >= kMinHeapPointer)
	{
		++g_capture.unresolvedHeapPointers;
		LOG("TrainingSaveStates: unexpected %s pointer 0x%08x", context, raw);
	}
}

int __fastcall HookedSerializeActiveObjectTable(void* table, void* unused, uint8_t* buffer)
{
	const int written = g_serializeActiveObjectTableOriginal(table, unused, buffer);

	if (!g_capture.active || table == nullptr || buffer == nullptr || written < 8)
		return written;

	if (buffer < g_capture.base || buffer + written > g_capture.base + g_capture.maxBytes)
		return written;

	const uint32_t capacity = SaveStateBlob::ReadBe32(buffer);
	const uint32_t tableBaseOffset = static_cast<uint32_t>(buffer - g_capture.base);

	for (uint32_t i = 0; i < capacity; ++i)
	{
		const uint32_t relOffset = tableBaseOffset + 8u + i * 5u + 1u;
		if (static_cast<size_t>(relOffset) + 4u > g_capture.maxBytes)
			break;

		const uint32_t raw = SaveStateBlob::ReadBe32(g_capture.base + relOffset);
		RecordGamePointer(relOffset, raw, SaveStateBlob::RelocKind::GameRva, "active object table");
	}

	return written;
}

int __fastcall HookedSerializeChara(uint8_t* buffer, void* chara)
{
	if (g_capture.active)
	{
		g_capture.lastBattleObject = nullptr;
		g_capture.lastBattleObjectEnd = nullptr;
	}

	const int written = g_serializeCharaOriginal(buffer, chara);

	if (!g_capture.active || buffer == nullptr || chara == nullptr)
		return written;

	if (g_capture.lastBattleObject != chara || g_capture.lastBattleObjectEnd == nullptr)
		return written;

	const uint8_t* const slotsBuf = g_capture.lastBattleObjectEnd;
	const size_t slotsBytes = static_cast<size_t>(SaveOff::kCharaChildSlotCount) * sizeof(uint32_t);
	if (slotsBuf < g_capture.base || slotsBuf + slotsBytes > g_capture.base + g_capture.maxBytes)
		return written;

	const auto* const charaBytes = static_cast<const uint8_t*>(chara);
	const uint32_t slotsBaseOffset = static_cast<uint32_t>(slotsBuf - g_capture.base);

	for (int i = 0; i < SaveOff::kCharaChildSlotCount; ++i)
	{
		const uint32_t blobOffset = slotsBaseOffset + static_cast<uint32_t>(i) * 4u;
		const uint32_t raw = SaveStateBlob::ReadBe32(g_capture.base + blobOffset);
		const uint32_t live = *reinterpret_cast<const uint32_t*>(
			charaBytes + SaveOff::kCharaChildSlots + static_cast<uintptr_t>(i) * 4u);

		if (raw != live)
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: chara child slot[%d] mismatch (buf 0x%08x vs obj 0x%08x)", i, raw, live);
			continue;
		}

		if (raw != 0 && IsAlignedSlotPointer(raw))
			RecordGamePointer(blobOffset, raw, SaveStateBlob::RelocKind::GameRva, "chara child slot");
	}

	return written;
}

int __fastcall HookedSerializeTrackedSlotData(void* slotData, void* unused, uint8_t* buffer)
{
	const int written = g_serializeTrackedSlotDataOriginal(slotData, unused, buffer);

	if (!g_capture.active || slotData == nullptr || buffer == nullptr || written < 0x30)
		return written;

	if (buffer < g_capture.base + SaveOff::kTrackedSlotHeaderBackOffset ||
		buffer + 0x30 > g_capture.base + g_capture.maxBytes)
	{
		return written;
	}

	const uint32_t baseOffset = static_cast<uint32_t>(buffer - g_capture.base);
	const uint32_t headerPtr = SaveStateBlob::ReadBe32(buffer - SaveOff::kTrackedSlotHeaderBackOffset);

	if (headerPtr != 0 && IsAlignedSlotPointer(headerPtr))
	{
		RecordGamePointer(baseOffset - SaveOff::kTrackedSlotHeaderBackOffset, headerPtr,
			SaveStateBlob::RelocKind::GameRva, "tracked slot header");
	}

	const uint32_t ownerPtr = SaveStateBlob::ReadLe32(buffer);
	uint32_t liveOwner = 0;

	if (ownerPtr != 0 &&
		TryRead(reinterpret_cast<uintptr_t>(slotData) + SaveOff::kTrackedSlotOwnerOffset, liveOwner) &&
		ownerPtr == liveOwner && IsAlignedSlotPointer(ownerPtr))
	{
		RecordGamePointer(baseOffset, ownerPtr, SaveStateBlob::RelocKind::GameRvaLe, "tracked slot owner");
	}

	return written;
}

void TryCaptureChildPointerVector(const uint8_t* objBytes, uint8_t* buffer, int written, uint32_t objBlobBase)
{
	const uint32_t vecBegin = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kObjChildVecBegin);
	const uint32_t vecEnd = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kObjChildVecEnd);
	if (vecBegin < kMinHeapPointer || vecEnd <= vecBegin)
		return;

	const uint32_t count = (vecEnd - vecBegin) >> 2;
	if (count == 0 || count > kMaxObjChildPointers)
		return;

	const int patternBytes = static_cast<int>(8u + count * 4u);
	if (written < patternBytes)
		return;

	std::vector<uint32_t> livePtrs(count);
	if (!TryReadMemory(livePtrs.data(), reinterpret_cast<const void*>(vecBegin), count * sizeof(uint32_t)))
		return;

	bool hasSlotPtr = false;
	for (uint32_t ptr : livePtrs)
	{
		if (ptr != 0 && IsAlignedSlotPointer(ptr))
		{
			hasSlotPtr = true;
			break;
		}
	}

	if (!hasSlotPtr)
		return;

	const uint32_t liveTag = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kObjChildVecTag);
	int matchedPos = -1;

	for (int pos = written - patternBytes; pos >= 0; --pos)
	{
		if (SaveStateBlob::ReadBe32(buffer + pos) != liveTag ||
			SaveStateBlob::ReadBe32(buffer + pos + 4) != count)
		{
			continue;
		}

		bool allMatch = true;
		for (uint32_t i = 0; i < count; ++i)
		{
			if (SaveStateBlob::ReadBe32(buffer + pos + 8 + static_cast<int>(i) * 4) != livePtrs[i])
			{
				allMatch = false;
				break;
			}
		}

		if (allMatch)
		{
			matchedPos = pos;
			break;
		}
	}

	if (matchedPos < 0)
	{
		++g_capture.unresolvedHeapPointers;
		LOG("TrainingSaveStates: could not locate child pointer vector (%u entries) in BattleObject", count);
		return;
	}

	for (uint32_t i = 0; i < count; ++i)
	{
		if (livePtrs[i] != 0 && IsAlignedSlotPointer(livePtrs[i]))
		{
			const uint32_t blobOffset = objBlobBase + static_cast<uint32_t>(matchedPos) + 8u + i * 4u;
			RecordGamePointer(blobOffset, livePtrs[i], SaveStateBlob::RelocKind::GameRva, "BattleObject child vector");
		}
	}
}

int __fastcall HookedSerializeEffectList(void* list, void* unused, uint8_t* buffer)
{
	const int written = g_serializeEffectListOriginal(list, unused, buffer);

	if (!g_capture.active || list == nullptr || buffer == nullptr)
		return written;

	if (buffer < g_capture.base || buffer >= g_capture.base + g_capture.maxBytes)
		return written;

	const int count = *reinterpret_cast<const int*>(list);
	if (count <= 0)
		return written;

	const uint32_t listBaseOffset = static_cast<uint32_t>(buffer - g_capture.base);

	for (int i = 0; i < count; ++i)
	{
		const uint32_t relOffset = listBaseOffset + 4u + static_cast<uint32_t>(i) * 4u;
		if (static_cast<size_t>(relOffset) + 4u > g_capture.maxBytes)
			break;

		const uint32_t raw = SaveStateBlob::ReadBe32(g_capture.base + relOffset);
		if (raw == 0)
			continue;

		if (raw >= g_capture.gameBase && raw < g_capture.gameEnd)
		{
			g_capture.relocations.push_back({ relOffset,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::GameRva),
				static_cast<uint32_t>(raw - g_capture.gameBase), 0, 0 });
		}
		else
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: unexpected effect list pointer 0x%08x", raw);
		}
	}

	return written;
}

int __fastcall HookedSerializeHitRecord(uint8_t* buffer, void* entry)
{
	const int written = g_serializeHitRecordOriginal(buffer, entry);

	if (!g_capture.active || buffer == nullptr || entry == nullptr)
		return written;

	if (buffer < g_capture.base || buffer + 8 > g_capture.base + g_capture.maxBytes)
		return written;

	const uint32_t blobBase = static_cast<uint32_t>(buffer - g_capture.base);
	const auto* const fields = static_cast<const uint32_t*>(entry);
	const uint32_t attacker = fields[0];
	const uint32_t attackParam = fields[1];

	if (attacker != 0)
	{
		if (attacker >= g_capture.gameBase && attacker < g_capture.gameEnd)
		{
			g_capture.relocations.push_back({ blobBase,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::GameRva),
				static_cast<uint32_t>(attacker - g_capture.gameBase), 0, 0 });
		}
		else if (attacker >= kMinHeapPointer)
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: unexpected HitRecord attacker 0x%08x", attacker);
		}
	}

	if (attackParam >= kMinHeapPointer)
	{
		int preferredAnchor = -1;
		if (attacker >= g_capture.gameBase && attacker < g_capture.gameEnd)
		{
			const uint32_t attackerBank = ReadDwordOrZero(attacker + SaveOff::kCharaAssetAnchor);
			preferredAnchor = FindAnchorIndex(g_capture.anchors, attackerBank);
		}

		uint32_t patIndex = 0;
		uint32_t frameIndex = 0;
		int matchedAnchor = -1;

		if (preferredAnchor >= 0 && preferredAnchor < kHa6BankAnchorCount &&
			ScanFrameExtraInBank(g_capture.anchors.ptrs[preferredAnchor], attackParam, patIndex, frameIndex))
		{
			matchedAnchor = preferredAnchor;
		}
		else
		{
			for (int anchor = 0; anchor < kHa6BankAnchorCount; ++anchor)
			{
				if (anchor == preferredAnchor)
					continue;

				if (ScanFrameExtraInBank(g_capture.anchors.ptrs[anchor], attackParam, patIndex, frameIndex))
				{
					matchedAnchor = anchor;
					break;
				}
			}
		}

		if (matchedAnchor >= 0)
		{
			g_capture.relocations.push_back({ blobBase + 4u,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::FrameExtraPtr),
				static_cast<uint32_t>(matchedAnchor), patIndex, frameIndex });
		}
		else
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: unanchored HitRecord attack pointer 0x%08x (attacker 0x%08x)",
				attackParam, attacker);
		}
	}

	return written;
}

bool TryCaptureHa6Pointers(const uint8_t* objBytes, uint32_t objBlobBase, int bankAnchor)
{
	const uint32_t rawPat = SaveStateBlob::ReadBe32(g_capture.base + objBlobBase + SaveOff::kBufOffPattern);
	const uint32_t rawFrame = SaveStateBlob::ReadBe32(g_capture.base + objBlobBase + SaveOff::kBufOffFrame);
	const uint32_t rawExtra = SaveStateBlob::ReadBe32(g_capture.base + objBlobBase + SaveOff::kBufOffFrameExtra);

	const uint32_t livePat = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaPatternPtr);
	const uint32_t liveFrame = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaFramePtr);
	const uint32_t liveExtra = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaFrameExtraPtr);

	if (rawPat != livePat || rawFrame != liveFrame || rawExtra != liveExtra)
		return false;

	if (rawPat == 0 && rawFrame == 0 && rawExtra == 0)
		return true;

	const uint32_t hintPattern = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaPattern);
	const uint32_t hintFrame = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaFrameIndex);

	const auto resolveWithAnchor = [&](int anchor) -> bool
	{
		if (anchor < 0 || anchor >= kHa6BankAnchorCount)
			return false;

		const uint32_t bankPtr = g_capture.anchors.ptrs[anchor];
		if (bankPtr < kMinHeapPointer)
			return false;

		uint32_t patIndex = hintPattern;
		uint32_t framePatIndex = hintPattern;
		uint32_t frameIndex = hintFrame;
		bool patOk = rawPat == 0;
		bool frameOk = rawFrame == 0;
		bool extraOk = rawExtra == 0;

		if (!patOk && FindPatternInBank(bankPtr, rawPat, hintPattern, patIndex))
			patOk = true;

		if (!frameOk && FindFrameInBank(bankPtr, rawFrame, patIndex, hintFrame, framePatIndex, frameIndex))
			frameOk = true;

		if (!extraOk && frameOk && ResolveHa6FrameExtra(bankPtr, framePatIndex, frameIndex) == rawExtra)
			extraOk = true;

		if (!patOk || !frameOk || !extraOk)
			return false;

		if (rawPat != 0)
		{
			g_capture.relocations.push_back({ objBlobBase + SaveOff::kBufOffPattern,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::PatternPtr),
				static_cast<uint32_t>(anchor), patIndex, 0 });
		}

		if (rawFrame != 0)
		{
			g_capture.relocations.push_back({ objBlobBase + SaveOff::kBufOffFrame,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::FramePtr),
				static_cast<uint32_t>(anchor), framePatIndex, frameIndex });
		}

		if (rawExtra != 0)
		{
			g_capture.relocations.push_back({ objBlobBase + SaveOff::kBufOffFrameExtra,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::FrameExtraPtr),
				static_cast<uint32_t>(anchor), framePatIndex, frameIndex });
		}

		return true;
	};

	if (resolveWithAnchor(bankAnchor))
		return true;

	for (int anchor = 0; anchor < kHa6BankAnchorCount; ++anchor)
	{
		if (anchor != bankAnchor && resolveWithAnchor(anchor))
			return true;
	}

	return false;
}

void TryCaptureSubObjAsset(const uint8_t* objBytes, uint8_t* buffer, int written, uint32_t objBlobBase)
{
	const uint32_t liveAsset = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaSubObjAsset);
	if (liveAsset < kMinHeapPointer)
		return;

	if (written < static_cast<int>(SaveOff::kSubObjSerializedBytes))
	{
		++g_capture.unresolvedHeapPointers;
		return;
	}

	const uint32_t livePat = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaPattern);
	const uint32_t liveFrame = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaFrameIndex);
	const uint8_t liveFlag = objBytes[SaveOff::kCharaSubObjFlag] != 0 ? 1u : 0u;
	const uint32_t livePrev = *reinterpret_cast<const uint32_t*>(objBytes + SaveOff::kCharaSubObjPrev);

	int matchedPos = -1;
	const int startPos = written - 4;
	const int minPos = static_cast<int>(SaveOff::kSubObjAssetBufOffset);

	for (int pos = startPos; pos >= minPos; --pos)
	{
		if (SaveStateBlob::ReadBe32(buffer + pos) != liveAsset)
			continue;

		if (SaveStateBlob::ReadBe32(buffer + pos - 4) != livePrev)
			continue;

		if (buffer[pos - 5] != liveFlag)
			continue;

		if (SaveStateBlob::ReadBe32(buffer + pos - SaveOff::kSubObjAssetBufOffset) != livePat ||
			SaveStateBlob::ReadBe32(buffer + pos - SaveOff::kSubObjAssetBufOffset + 4) != liveFrame)
		{
			continue;
		}

		matchedPos = pos;
		break;
	}

	if (matchedPos < 0)
	{
		++g_capture.unresolvedHeapPointers;
		LOG("TrainingSaveStates: could not locate subobj asset 0x%08x in BattleObject", liveAsset);
		return;
	}

	const uint32_t blobOffset = objBlobBase + static_cast<uint32_t>(matchedPos);

	if (liveAsset >= g_capture.gameBase && liveAsset < g_capture.gameEnd)
	{
		g_capture.relocations.push_back({ blobOffset,
			static_cast<uint32_t>(SaveStateBlob::RelocKind::GameRva),
			static_cast<uint32_t>(liveAsset - g_capture.gameBase), 0, 0 });
		return;
	}

	const int anchorIndex = FindAnchorIndex(g_capture.anchors, liveAsset);
	if (anchorIndex >= 0)
	{
		g_capture.relocations.push_back({ blobOffset,
			static_cast<uint32_t>(SaveStateBlob::RelocKind::AssetAnchor),
			static_cast<uint32_t>(anchorIndex), 0, 0 });
		return;
	}

	uint32_t probe = 0;
	if (TryRead(liveAsset, probe))
	{
		++g_capture.unresolvedHeapPointers;
		LOG("TrainingSaveStates: unanchored subobj asset pointer 0x%08x", liveAsset);
	}
}

int __fastcall HookedSerializeBattleObject(uint8_t* buffer, void* object)
{
	const int written = g_serializeObjectOriginal(buffer, object);

	if (!g_capture.active || buffer == nullptr || object == nullptr)
		return written;

	if (buffer < g_capture.base || buffer >= g_capture.base + g_capture.maxBytes)
		return written;

	const uint32_t objBlobBase = static_cast<uint32_t>(buffer - g_capture.base);
	const auto* const objBytes = static_cast<const uint8_t*>(object);

	for (const FieldBinding& field : kSlotPointerFields)
	{
		const uint32_t blobOffset = objBlobBase + field.bufferOffset;
		if (static_cast<size_t>(blobOffset) + 4u > g_capture.maxBytes)
			continue;

		const uint32_t raw = SaveStateBlob::ReadBe32(g_capture.base + blobOffset);
		const uint32_t live = *reinterpret_cast<const uint32_t*>(objBytes + field.objectOffset);

		if (raw != live)
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: field +0x%x mismatch (buf 0x%08x vs obj 0x%08x)",
				static_cast<unsigned>(field.objectOffset), raw, live);
			continue;
		}

		if (raw != 0 && IsAlignedSlotPointer(raw))
		{
			g_capture.relocations.push_back({ blobOffset,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::GameRva),
				static_cast<uint32_t>(raw - g_capture.gameBase), 0, 0 });
		}
	}

	int bankAnchor = -1;

	for (const FieldBinding& field : kDirectAssetFields)
	{
		const uint32_t blobOffset = objBlobBase + field.bufferOffset;
		if (static_cast<size_t>(blobOffset) + 4u > g_capture.maxBytes)
			continue;

		const uint32_t raw = SaveStateBlob::ReadBe32(g_capture.base + blobOffset);
		const uint32_t live = *reinterpret_cast<const uint32_t*>(objBytes + field.objectOffset);

		if (raw != live)
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: asset +0x%x mismatch (buf 0x%08x vs obj 0x%08x)",
				static_cast<unsigned>(field.objectOffset), raw, live);
			continue;
		}

		if (raw == 0)
			continue;

		if (raw >= g_capture.gameBase && raw < g_capture.gameEnd)
		{
			g_capture.relocations.push_back({ blobOffset,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::GameRva),
				static_cast<uint32_t>(raw - g_capture.gameBase), 0, 0 });
			continue;
		}

		const int anchorIndex = FindAnchorIndex(g_capture.anchors, raw);
		if (anchorIndex >= 0)
		{
			if (field.objectOffset == SaveOff::kCharaAssetAnchor)
				bankAnchor = anchorIndex;

			g_capture.relocations.push_back({ blobOffset,
				static_cast<uint32_t>(SaveStateBlob::RelocKind::AssetAnchor),
				static_cast<uint32_t>(anchorIndex), 0, 0 });
			continue;
		}

		uint32_t probe = 0;
		if (raw >= kMinHeapPointer && TryRead(raw, probe))
		{
			++g_capture.unresolvedHeapPointers;
			LOG("TrainingSaveStates: unanchored heap pointer at obj 0x%p +0x%x = 0x%08x",
				object, static_cast<unsigned>(field.objectOffset), raw);
		}
	}

	if (static_cast<size_t>(objBlobBase) + SaveOff::kBufOffFrameExtra + 4u <= g_capture.maxBytes &&
		!TryCaptureHa6Pointers(objBytes, objBlobBase, bankAnchor))
	{
		++g_capture.unresolvedHeapPointers;
		LOG("TrainingSaveStates: unanchored ha6 pointers at obj 0x%p (+6f8=0x%08x +6fc=0x%08x +700=0x%08x bank=%d)",
			object,
			SaveStateBlob::ReadBe32(g_capture.base + objBlobBase + SaveOff::kBufOffPattern),
			SaveStateBlob::ReadBe32(g_capture.base + objBlobBase + SaveOff::kBufOffFrame),
			SaveStateBlob::ReadBe32(g_capture.base + objBlobBase + SaveOff::kBufOffFrameExtra),
			bankAnchor);
	}

	TryCaptureSubObjAsset(objBytes, buffer, written, objBlobBase);
	TryCaptureChildPointerVector(objBytes, buffer, written, objBlobBase);

	g_capture.lastBattleObject = object;
	g_capture.lastBattleObjectEnd = written > 0 ? buffer + written : nullptr;
	return written;
}

int __stdcall HookedSerializeBattleState(int mode, uint8_t* buffer, int unused)
{
	const bool shouldCapture = mode == 0 && buffer == g_anchors.nativeBuffer && TrainingSaveStates::IsAvailable();
	if (!shouldCapture)
		return g_serializeOriginal(mode, buffer, unused);

	int targetSlot = g_selectedSlot.load(std::memory_order_acquire);
	if (!ValidSlot(targetSlot))
		targetSlot = 0;

	const BattleAddresses& battle = BattleMap::Addresses();

	g_capture.active = g_anchors.relocationReady;
	g_capture.base = buffer;
	g_capture.maxBytes = SaveOff::kBufferSize;
	g_capture.gameBase = GetGameBaseAddress();
	g_capture.gameEnd = g_capture.gameBase + GetGameModuleSize();
	g_capture.charaBase = battle.charaArray;
	g_capture.charaStride = battle.charaStride;
	g_capture.effectBase = g_anchors.effectArrayBase;
	g_capture.effectStride = g_anchors.effectArrayStride;
	g_capture.effectCount = g_anchors.effectArrayCount;
	g_capture.commonObj = g_anchors.commonObj;
	g_capture.relocations.clear();
	g_capture.unresolvedHeapPointers = g_anchors.relocationReady ? 0 : 1;
	g_capture.lastBattleObject = nullptr;
	g_capture.lastBattleObjectEnd = nullptr;
	CaptureLiveAnchors(g_capture.anchors);

	const RecordingState recording = RecordingStates::Capture();
	const int written = g_serializeOriginal(mode, buffer, unused);

	g_capture.active = false;

	if (written <= 0 || static_cast<size_t>(written) > SaveOff::kBufferSize)
		return written;

	const int p1 = PaletteOwner::CharaNumber(0);
	const int p2 = PaletteOwner::CharaNumber(1);
	if (p1 < 0 || p2 < 0)
		return written;

	SaveStateBlob::Snapshot snapshot;
	snapshot.buildStamp = ImageScanner::TimeDateStamp();
	snapshot.p1Chara = p1;
	snapshot.p2Chara = p2;
	snapshot.flags = g_capture.unresolvedHeapPointers > 0 ? SaveStateBlob::kFlagUnresolvedHeapPointer : 0u;
	snapshot.data.assign(buffer, buffer + written);
	snapshot.relocations = g_capture.relocations;

	const bool willPersist = snapshot.flags == 0 && g_anchors.relocationReady;
	const size_t relocCount = snapshot.relocations.size();
	ScanJob pendingScan = {};
	bool needScan = false;

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (p1 != g_matchP1 || p2 != g_matchP2 || AnchorsChanged(g_capture.anchors, g_matchAnchors))
		{
			StartNewMatchLocked(p1, p2, g_capture.anchors, pendingScan);
			needScan = g_anchors.relocationReady;
			if (!needScan)
				g_matchScanDone = true;
		}

		g_userTouchedSlot = true;
		g_pendingAutoActivateSlot.store(kNoSlot, std::memory_order_release);

		SlotEntry& slot = g_slots[targetSlot];
		slot.hasSessionData = true;
		slot.sessionId = g_sessionId;
		slot.sessionData = snapshot.data;
		slot.recording = recording;
		g_nativeRecording = recording;
		slot.hasDiskFile = willPersist;
		slot.hasDiskSnapshot = false;
		slot.diskSnapshot = {};
		UpdateSlotMaskLocked();
	}

	g_selectedSlot.store(targetSlot, std::memory_order_release);

	if (willPersist)
	{
		SaveJob job;
		job.p1 = p1;
		job.p2 = p2;
		job.slot = targetSlot;
		job.snapshot = std::move(snapshot);
		QueueSaveJob(std::move(job));
	}

	if (needScan)
		QueueScanJob(pendingScan);

	GameSound::PlayConfirm();
	LOG("TrainingSaveStates: saved slot %d (p1=%d p2=%d bytes=%d relocs=%u unresolved=%d disk=%s)",
		targetSlot + 1, p1, p2, written, static_cast<unsigned>(relocCount),
		g_capture.unresolvedHeapPointers, willPersist ? "queued" : "session-only");

	return written;
}

uint8_t ReadTrainingHeldDirection()
{
	if (g_anchors.fetchPadByPlayerFn == nullptr || g_anchors.trainingPlayerGlobal == 0)
		return 0;

	int32_t player = 0;
	if (!TryRead(g_anchors.trainingPlayerGlobal, player) || player < 0 || player > 1)
		return 0;

	uint8_t pad[SaveOff::kPadInputSize] = {};
	const uint32_t leverInit = SaveOff::kPadLeverInit;
	std::memcpy(pad + 0x04, &leverInit, sizeof(leverInit));
	std::memcpy(pad + 0x38, &leverInit, sizeof(leverInit));

	uint8_t* const destination = pad;
	const uintptr_t fetch = reinterpret_cast<uintptr_t>(g_anchors.fetchPadByPlayerFn);

	__asm
	{
		mov ecx, destination
		mov edx, player
		push 0
		mov eax, fetch
		call eax
		add esp, 4
	}

	return pad[4];
}

int __cdecl HookedCheckTrainingResetInput()
{
	const int result = g_resetInputOriginal();
	if (result == 0 || !TrainingSaveStates::IsAvailable())
		return result;

	const ULONGLONG now = GetTickCount64();
	if (now < g_resetSuppressUntil.load(std::memory_order_acquire))
		return 0;

	const int direction = g_settings.loadStateDirection;

	if (direction != 0 && ReadTrainingHeldDirection() == direction)
	{
		const int slot = g_selectedSlot.load(std::memory_order_acquire);
		if (!TrainingSaveStates::HasSlot(slot))
			return result;

		g_resetSuppressUntil.store(now + kPostLoadResetCooldownMs, std::memory_order_release);
		g_shortcutDirection.store(direction, std::memory_order_release);
		g_pendingLoadSlot.store(slot, std::memory_order_release);
		return 0;
	}

	return result;
}

int IgnoreShortcutDirection(int player, int lever)
{
	if (!g_leverRelease.IsArmed() || player == PlayerControl::GetDummySide())
		return lever;

	return g_leverRelease.Filter(lever, ReadTrainingHeldDirection(), GameState::FrameCounter());
}

void __fastcall HookedApplyDummySettings(int side, int keepSlot)
{
	g_applyDummySettingsOriginal(side, keepSlot);

	if (!g_nativeLoadRunning)
		return;

	g_nativeLoadRunning = false;
	g_leverRelease.Arm(g_shortcutDirection.exchange(0, std::memory_order_acq_rel));

	std::lock_guard<std::mutex> lock(g_mutex);
	RecordingStates::Restore(g_nativeRecording);
}

void SetAllSaveHooksEnabled(bool enabled)
{
	HookManager::SetHooksEnabled({
		g_anchors.serialize,
		g_anchors.serializeActiveObjectTable,
		g_anchors.serializeChara,
		g_anchors.serializeEffectList,
		g_anchors.serializeHitRecord,
		g_anchors.serializeBattleObject,
		g_anchors.serializeTrackedSlotData,
		g_anchors.deserializeHudOverlay,
		g_anchors.deserializePaniManager,
		g_anchors.deserializePaniAnime,
		g_anchors.checkResetFn,
		RecordingStates::ApplyDummySettings(),
	}, enabled);
}

void ParkHooksOutsideTraining()
{
	const bool wanted = GameState::IsOfflineTraining();
	if (wanted == g_hooksEnabled)
		return;

	g_hooksEnabled = wanted;
	SetAllSaveHooksEnabled(wanted);
	LOG("TrainingSaveStates: hooks %s", wanted ? "back on" : "parked outside training");
}

bool ResolveResetAnchors()
{
	if (g_anchors.activeFlag == 0 || g_anchors.requestField == 0)
		return false;

	uint8_t cmpActive[7] = { SaveOff::kCmpGlobalZero[0], SaveOff::kCmpGlobalZero[1], 0, 0, 0, 0, 0x00 };
	const auto active32 = static_cast<uint32_t>(g_anchors.activeFlag);
	std::memcpy(cmpActive + 2, &active32, 4);

	uint8_t setLoad[10] = { SaveOff::kStoreZeroGlobal[0], SaveOff::kStoreZeroGlobal[1] };
	const auto req32 = static_cast<uint32_t>(g_anchors.requestField);
	std::memcpy(setLoad + 2, &req32, 4);
	std::memcpy(setLoad + 6, &SaveOff::kRequestLoad, 4);

	std::set<uint8_t*> resetFns;
	for (uint8_t* hit : ImageScanner::FindBytes(ImageScanner::Code(), cmpActive, sizeof(cmpActive)))
	{
		if (!ImageScanner::Contains(hit, 0x24, setLoad, sizeof(setLoad)))
			continue;

		for (size_t back = 9; back <= 0x28; ++back)
		{
			const uint8_t* const site = hit - back;
			if (site[0] == SaveOff::kCall &&
				std::memcmp(site + 5, SaveOff::kTestEaxJe, sizeof(SaveOff::kTestEaxJe)) == 0)
			{
				uint8_t* const target = ImageScanner::CallTargetOf(site);
				if (target != nullptr)
					resetFns.insert(target);
				break;
			}
		}
	}

	if (resetFns.size() != 1)
	{
		LOG("TrainingSaveStates: CheckTrainingResetInput has %u candidate(s)",
			static_cast<unsigned>(resetFns.size()));
		return false;
	}

	uint8_t* const resetFn = *resetFns.begin();
	const size_t len = ImageScanner::FunctionLength(resetFn);

	for (size_t i = 0; i + 10 <= len; ++i)
	{
		if (g_anchors.trainingPlayerGlobal == 0 &&
			std::memcmp(resetFn + i, SaveOff::kLoadEdiGlobal, sizeof(SaveOff::kLoadEdiGlobal)) == 0)
		{
			const uintptr_t addr = ImageScanner::ReadDword(resetFn + i + 2);
			if (ImageScanner::InData(addr))
				g_anchors.trainingPlayerGlobal = addr;
		}

		if (g_anchors.fetchPadByPlayerFn == nullptr &&
			std::memcmp(resetFn + i, SaveOff::kPushZeroMovEdxEdi, sizeof(SaveOff::kPushZeroMovEdxEdi)) == 0)
		{
			for (size_t k = 4; k + 10 <= 0x30 && i + k + 10 <= len; ++k)
			{
				if (resetFn[i + k] == SaveOff::kCall &&
					std::memcmp(resetFn + i + k + 5, SaveOff::kPadCleanTail, sizeof(SaveOff::kPadCleanTail)) == 0)
				{
					g_anchors.fetchPadByPlayerFn = ImageScanner::CallTargetOf(resetFn + i + k);
					break;
				}
			}
		}
	}

	if (g_anchors.trainingPlayerGlobal == 0 || g_anchors.fetchPadByPlayerFn == nullptr)
	{
		LOG("TrainingSaveStates: reset input helpers unavailable (player=0x%X fetch=%p)",
			static_cast<unsigned>(g_anchors.trainingPlayerGlobal), g_anchors.fetchPadByPlayerFn);
		return false;
	}

	g_anchors.checkResetFn = resetFn;
	Anchors::Record("Training reset input", reinterpret_cast<uintptr_t>(resetFn), "direction + Reset load state");
	return true;
}

bool ResolveEffectPool()
{
	const uintptr_t effectList = BattleMap::Addresses().effectList;
	if (effectList == 0)
		return false;

	uint8_t incList[6] = { ObjOff::kCountUp[0], ObjOff::kCountUp[1] };
	const auto list32 = static_cast<uint32_t>(effectList);
	std::memcpy(incList + 2, &list32, 4);

	std::set<uint8_t*> spawnFns;
	for (uint8_t* hit : ImageScanner::FindBytes(ImageScanner::Code(),
		SaveOff::kEffectSpawnActive, sizeof(SaveOff::kEffectSpawnActive)))
	{
		if (!ImageScanner::Contains(hit, 0x24, incList, sizeof(incList)))
			continue;

		uint8_t* const fn = ImageScanner::FunctionStart(hit);
		if (fn != nullptr)
			spawnFns.insert(fn);
	}

	if (spawnFns.size() != 1)
		return false;

	std::set<uint8_t*> allocFns;
	for (uint8_t* caller : ImageScanner::CallerFunctions(*spawnFns.begin()))
	{
		const size_t len = ImageScanner::FunctionLength(caller);
		for (size_t i = 0; i + 9 <= len; ++i)
		{
			if (caller[i] == SaveOff::kCall &&
				std::memcmp(caller + i + 5, SaveOff::kEffectAllocCheck, sizeof(SaveOff::kEffectAllocCheck)) == 0)
			{
				uint8_t* const target = ImageScanner::CallTargetOf(caller + i);
				if (target != nullptr)
					allocFns.insert(target);
				break;
			}
		}
	}

	if (allocFns.size() != 1)
		return false;

	const uint8_t* const allocFn = *allocFns.begin();
	const size_t len = ImageScanner::FunctionLength(allocFn);
	uint32_t count = 0;
	uint32_t stride = 0;
	uintptr_t base = 0;

	for (size_t i = 0; i + 6 <= len; ++i)
	{
		if (count == 0 && std::memcmp(allocFn + i, SaveOff::kEffectAllocCmpCount, sizeof(SaveOff::kEffectAllocCmpCount)) == 0)
			count = ImageScanner::ReadDword(allocFn + i + 2);

		if (std::memcmp(allocFn + i, SaveOff::kEffectAllocImul, sizeof(SaveOff::kEffectAllocImul)) == 0)
			stride = ImageScanner::ReadDword(allocFn + i + 2);

		if (allocFn[i] == SaveOff::kAddEaxImm)
		{
			const uintptr_t candidate = ImageScanner::ReadDword(allocFn + i + 1);
			if (ImageScanner::InData(candidate))
				base = candidate;
		}
	}

	if (base == 0 || stride == 0 || count == 0)
		return false;

	g_anchors.effectArrayBase = base;
	g_anchors.effectArrayStride = stride;
	g_anchors.effectArrayCount = count;
	return true;
}

bool ResolveRelocationAnchors()
{
	const BattleAddresses& battle = BattleMap::Addresses();
	if (battle.charaArray == 0 || battle.charaStride == 0 || battle.effectList == 0)
		return false;

	uint8_t loadChara[5] = { SaveOff::kMovEsiImm };
	const auto chara32 = static_cast<uint32_t>(battle.charaArray);
	std::memcpy(loadChara + 1, &chara32, 4);

	uint8_t loadEffectList[5] = { SaveOff::kMovEcxImm };
	const auto effectList32 = static_cast<uint32_t>(battle.effectList);
	std::memcpy(loadEffectList + 1, &effectList32, 4);

	const std::vector<uint8_t*> serTargets = ImageScanner::CallTargets(g_anchors.serialize);

	for (uint8_t* target : serTargets)
	{
		const size_t len = ImageScanner::FunctionLength(target);
		if (len == 0)
			continue;

		if (g_anchors.serializeChara == nullptr &&
			ImageScanner::Contains(target, len, loadChara, sizeof(loadChara)))
		{
			for (size_t i = 0; i + sizeof(SaveOff::kCharaLoopCall) + 4 <= len; ++i)
			{
				if (std::memcmp(target + i, SaveOff::kCharaLoopCall, sizeof(SaveOff::kCharaLoopCall)) == 0)
				{
					g_anchors.serializeChara = ImageScanner::CallTargetOf(target + i + 4);
					break;
				}
			}
		}

		if (g_anchors.serializeActiveObjectTable == nullptr &&
			ImageScanner::Contains(target, len, SaveOff::kActiveObjectStep, sizeof(SaveOff::kActiveObjectStep)))
		{
			g_anchors.serializeActiveObjectTable = target;
		}

		if (g_anchors.serializeTrackedSlotData == nullptr &&
			ImageScanner::Contains(target, len, SaveOff::kTrackedSlotsLoop, sizeof(SaveOff::kTrackedSlotsLoop)))
		{
			for (size_t i = 0; i + sizeof(SaveOff::kTrackedSlotCall) + 4 <= len; ++i)
			{
				if (std::memcmp(target + i, SaveOff::kTrackedSlotCall, sizeof(SaveOff::kTrackedSlotCall)) == 0)
				{
					g_anchors.serializeTrackedSlotData = ImageScanner::CallTargetOf(target + i + 1);
					break;
				}
			}
		}

		if ((g_anchors.serializeEffectList == nullptr || g_anchors.commonObj == 0) &&
			ImageScanner::Contains(target, len, loadEffectList, sizeof(loadEffectList)))
		{
			for (size_t i = 0; i + 12 <= len; ++i)
			{
				if (g_anchors.serializeEffectList == nullptr &&
					std::memcmp(target + i, loadEffectList, sizeof(loadEffectList)) == 0 &&
					std::memcmp(target + i + 5, SaveOff::kEffectListCall, sizeof(SaveOff::kEffectListCall)) == 0)
				{
					g_anchors.serializeEffectList = ImageScanner::CallTargetOf(target + i + 6);
				}

				if (g_anchors.commonObj == 0 &&
					target[i] == SaveOff::kMovEdxImm &&
					std::memcmp(target + i + 5, SaveOff::kCommonObjCall, sizeof(SaveOff::kCommonObjCall)) == 0)
				{
					const uintptr_t candidate = ImageScanner::ReadDword(target + i + 1);
					if (ImageScanner::InData(candidate))
						g_anchors.commonObj = candidate;
				}
			}
		}
	}

	if (g_anchors.serializeEffectList != nullptr)
	{
		const size_t len = ImageScanner::FunctionLength(g_anchors.serializeEffectList);
		for (size_t i = 0; i + sizeof(SaveOff::kCommonObjCall) + 4 <= len; ++i)
		{
			if (std::memcmp(g_anchors.serializeEffectList + i,
				SaveOff::kCommonObjCall, sizeof(SaveOff::kCommonObjCall)) == 0)
			{
				g_anchors.serializeBattleObject = ImageScanner::CallTargetOf(g_anchors.serializeEffectList + i + 2);
				break;
			}
		}
	}

	if (g_anchors.serializeBattleObject != nullptr)
	{
		const size_t len = ImageScanner::FunctionLength(g_anchors.serializeBattleObject);
		for (size_t i = 0; i + 14 <= len; ++i)
		{
			if (std::memcmp(g_anchors.serializeBattleObject + i,
				SaveOff::kHitRecordCallHead, sizeof(SaveOff::kHitRecordCallHead)) == 0 &&
				std::memcmp(g_anchors.serializeBattleObject + i + 9,
					SaveOff::kHitRecordCallTail, sizeof(SaveOff::kHitRecordCallTail)) == 0)
			{
				g_anchors.serializeHitRecord = ImageScanner::CallTargetOf(g_anchors.serializeBattleObject + i + 4);
				break;
			}
		}
	}

	const std::vector<uint8_t*> desTargets = ImageScanner::CallTargets(g_anchors.deserialize);
	for (uint8_t* target : desTargets)
	{
		const size_t len = ImageScanner::FunctionLength(target);
		if (len == 0 || !ImageScanner::Contains(target, len, SaveOff::kHudOverlayLoop, sizeof(SaveOff::kHudOverlayLoop)))
			continue;

		for (size_t i = 0; i + 0x18 <= len; ++i)
		{
			if (std::memcmp(target + i, SaveOff::kHudOverlayLoad, sizeof(SaveOff::kHudOverlayLoad)) == 0 &&
				ImageScanner::Contains(target + i, 0x1E, SaveOff::kHudOverlayLoop, sizeof(SaveOff::kHudOverlayLoop)))
			{
				const uintptr_t slots = ImageScanner::ReadDword(target + i + 2);
				if (ImageScanner::InData(slots))
				{
					g_anchors.deserializeHudOverlay = target;
					g_anchors.hudOverlaySlots = slots;
					break;
				}
			}
		}

		if (g_anchors.deserializeHudOverlay != nullptr)
			break;
	}

	if (g_anchors.deserializeHudOverlay != nullptr)
	{
		const size_t len = ImageScanner::FunctionLength(g_anchors.deserializeHudOverlay);
		uint8_t* prevTarget = nullptr;
		size_t prevPos = 0;
		for (size_t i = 0; i + 5 <= len; ++i)
		{
			if (g_anchors.deserializeHudOverlay[i] != SaveOff::kCall)
				continue;

			uint8_t* const target = ImageScanner::CallTargetOf(g_anchors.deserializeHudOverlay + i);
			if (target == nullptr)
				continue;

			if (target == prevTarget && i - prevPos <= 0x14)
			{
				g_anchors.deserializePaniManager = target;
				break;
			}

			prevTarget = target;
			prevPos = i;
		}
	}

	if (g_anchors.deserializePaniManager != nullptr)
	{
		const size_t len = ImageScanner::FunctionLength(g_anchors.deserializePaniManager);
		for (size_t i = 0; i + 13 <= len; ++i)
		{
			if (std::memcmp(g_anchors.deserializePaniManager + i,
				SaveOff::kPaniAnimeCallHead, sizeof(SaveOff::kPaniAnimeCallHead)) == 0 &&
				std::memcmp(g_anchors.deserializePaniManager + i + 8,
					SaveOff::kPaniAnimeCallTail, sizeof(SaveOff::kPaniAnimeCallTail)) == 0)
			{
				g_anchors.deserializePaniAnime = ImageScanner::CallTargetOf(g_anchors.deserializePaniManager + i + 3);
				break;
			}
		}
	}

	const bool effectPoolOk = ResolveEffectPool();

	g_anchors.relocationReady =
		g_anchors.serializeChara != nullptr &&
		g_anchors.serializeBattleObject != nullptr &&
		g_anchors.serializeActiveObjectTable != nullptr &&
		g_anchors.serializeEffectList != nullptr &&
		g_anchors.serializeHitRecord != nullptr &&
		g_anchors.serializeTrackedSlotData != nullptr &&
		g_anchors.deserializeHudOverlay != nullptr &&
		g_anchors.deserializePaniManager != nullptr &&
		g_anchors.deserializePaniAnime != nullptr &&
		g_anchors.commonObj != 0 &&
		g_anchors.hudOverlaySlots != 0 &&
		effectPoolOk;

	if (!g_anchors.relocationReady)
	{
		LOG("TrainingSaveStates: relocation anchors incomplete (chara=%p obj=%p act=%p eff=%p hit=%p trk=%p hud=%p pani=%p anime=%p common=0x%X hudSlots=0x%X effPool=%d)",
			g_anchors.serializeChara, g_anchors.serializeBattleObject, g_anchors.serializeActiveObjectTable,
			g_anchors.serializeEffectList, g_anchors.serializeHitRecord, g_anchors.serializeTrackedSlotData,
			g_anchors.deserializeHudOverlay, g_anchors.deserializePaniManager, g_anchors.deserializePaniAnime,
			static_cast<unsigned>(g_anchors.commonObj), static_cast<unsigned>(g_anchors.hudOverlaySlots),
			effectPoolOk ? 1 : 0);
	}

	return g_anchors.relocationReady;
}

bool ResolveSaveAnchors()
{
	const std::vector<uint8_t*> hits = ImageScanner::FindBytes(
		ImageScanner::Code(), SaveOff::kSaveGameStateSizePattern, sizeof(SaveOff::kSaveGameStateSizePattern));

	if (hits.size() != 1)
	{
		LOG("TrainingSaveStates: save_game_state anchor has %u hit(s)", static_cast<unsigned>(hits.size()));
		return false;
	}

	const uint8_t* const saveCb = ImageScanner::FunctionStart(hits.front());
	if (saveCb == nullptr)
		return false;

	const size_t cbLen = ImageScanner::FunctionLength(saveCb);
	uint8_t* serializeFn = nullptr;
	for (size_t i = 0; i + 7 <= cbLen; ++i)
	{
		if (saveCb[i] == SaveOff::kPushImm8 && saveCb[i + 1] == SaveOff::kPushMode1 && saveCb[i + 2] == SaveOff::kCall)
		{
			serializeFn = ImageScanner::CallTargetOf(saveCb + i + 2);
			if (serializeFn != nullptr)
				break;
		}
	}

	if (serializeFn == nullptr)
	{
		LOG("TrainingSaveStates: could not locate SerializeBattleState");
		return false;
	}

	std::set<uintptr_t> buffers;
	std::set<uint8_t*> deserializers;
	std::set<uintptr_t> activeFlags;
	std::set<uintptr_t> dirtyFlags;
	std::set<uintptr_t> requests;

	for (uint8_t* site : ImageScanner::CallersOf(serializeFn))
	{
		if (site[-7] != SaveOff::kPushImm32 || site[-2] != SaveOff::kPushImm8 || site[-1] != SaveOff::kPushMode0)
			continue;

		const uintptr_t buf = ImageScanner::ReadDword(site - 6);
		if (!ImageScanner::InData(buf))
			continue;

		buffers.insert(buf);

		for (size_t k = 5; k < 0x24; ++k)
		{
			if (std::memcmp(site + k, SaveOff::kStoreEcxGlobal, sizeof(SaveOff::kStoreEcxGlobal)) == 0)
			{
				const uintptr_t flag = ImageScanner::ReadDword(site + k + 2);
				if (ImageScanner::InData(flag))
					activeFlags.insert(flag);
			}
			else if (site[k] == SaveOff::kStoreEaxGlobal)
			{
				const uintptr_t dirty = ImageScanner::ReadDword(site + k + 1);
				if (ImageScanner::InData(dirty))
					dirtyFlags.insert(dirty);
			}
		}

		const uint8_t* const fn = ImageScanner::FunctionStart(site);
		if (fn == nullptr)
			continue;

		const size_t fnLen = ImageScanner::FunctionLength(fn);
		for (size_t i = 0; i + 12 <= fnLen; ++i)
		{
			if (fn[i] == SaveOff::kPushImm32 && ImageScanner::ReadDword(fn + i + 1) == buf &&
				fn[i + 5] == SaveOff::kPushImm8 && fn[i + 6] == SaveOff::kPushMode0 &&
				fn[i + 7] == SaveOff::kCall)
			{
				uint8_t* const target = ImageScanner::CallTargetOf(fn + i + 7);
				if (target != nullptr && target != serializeFn)
				{
					deserializers.insert(target);

					for (size_t m = 12; m + 10 <= 0x28 && i + m + 10 <= fnLen; ++m)
					{
						if (std::memcmp(fn + i + m, SaveOff::kStoreZeroGlobal, sizeof(SaveOff::kStoreZeroGlobal)) == 0 &&
							ImageScanner::ReadDword(fn + i + m + 6) == 0)
						{
							const uintptr_t addr = ImageScanner::ReadDword(fn + i + m + 2);
							if (ImageScanner::InData(addr) && dirtyFlags.count(addr) == 0)
								requests.insert(addr);
						}
					}
				}
			}
		}
	}

	if (buffers.size() != 1 || deserializers.size() != 1)
	{
		LOG("TrainingSaveStates: buffers=%u deserializers=%u",
			static_cast<unsigned>(buffers.size()), static_cast<unsigned>(deserializers.size()));
		return false;
	}

	g_anchors.serialize = serializeFn;
	g_anchors.deserialize = *deserializers.begin();
	g_anchors.nativeBuffer = reinterpret_cast<uint8_t*>(*buffers.begin());
	if (activeFlags.size() == 1)
		g_anchors.activeFlag = *activeFlags.begin();
	if (dirtyFlags.size() == 1)
		g_anchors.dirtyFlag = *dirtyFlags.begin();
	if (requests.size() == 1)
		g_anchors.requestField = *requests.begin();

	Anchors::Record("Serialize battle state", reinterpret_cast<uintptr_t>(g_anchors.serialize), "training save states");
	Anchors::Record("Deserialize battle state", reinterpret_cast<uintptr_t>(g_anchors.deserialize), "training load states");
	Anchors::Record("Training save buffer", reinterpret_cast<uintptr_t>(g_anchors.nativeBuffer), "1 MiB battle snapshot");
	return true;
}

}

bool TrainingSaveStates::Install()
{
	if (g_installed)
		return true;

	if (!ImageScanner::Initialize() || !ResolveSaveAnchors() ||
		g_anchors.requestField == 0 || g_anchors.activeFlag == 0)
	{
		sprintf_s(g_status, "save state anchors unavailable in this game version");
		return false;
	}

	if (ResolveRelocationAnchors())
	{
		const bool relocHooked =
			HookManager::CreateHook(g_anchors.serializeActiveObjectTable,
				reinterpret_cast<void*>(&HookedSerializeActiveObjectTable),
				reinterpret_cast<void**>(&g_serializeActiveObjectTableOriginal), "TrainingSaveStates::SerializeActiveObjectTable") &&
			HookManager::CreateHook(g_anchors.serializeChara,
				reinterpret_cast<void*>(&HookedSerializeChara),
				reinterpret_cast<void**>(&g_serializeCharaOriginal), "TrainingSaveStates::SerializeChara") &&
			HookManager::CreateHook(g_anchors.serializeEffectList,
				reinterpret_cast<void*>(&HookedSerializeEffectList),
				reinterpret_cast<void**>(&g_serializeEffectListOriginal), "TrainingSaveStates::SerializeEffectList") &&
			HookManager::CreateHook(g_anchors.serializeHitRecord,
				reinterpret_cast<void*>(&HookedSerializeHitRecord),
				reinterpret_cast<void**>(&g_serializeHitRecordOriginal), "TrainingSaveStates::SerializeHitRecord") &&
			HookManager::CreateHook(g_anchors.serializeBattleObject,
				reinterpret_cast<void*>(&HookedSerializeBattleObject),
				reinterpret_cast<void**>(&g_serializeObjectOriginal), "TrainingSaveStates::SerializeBattleObject") &&
			HookManager::CreateHook(g_anchors.serializeTrackedSlotData,
				reinterpret_cast<void*>(&HookedSerializeTrackedSlotData),
				reinterpret_cast<void**>(&g_serializeTrackedSlotDataOriginal), "TrainingSaveStates::SerializeTrackedSlotData") &&
			HookManager::CreateHook(g_anchors.deserializeHudOverlay,
				reinterpret_cast<void*>(&HookedDeserializeHudOverlay),
				reinterpret_cast<void**>(&g_deserializeHudOverlayOriginal), "TrainingSaveStates::DeserializeHudOverlay") &&
			HookManager::CreateHook(g_anchors.deserializePaniManager,
				reinterpret_cast<void*>(&HookedDeserializePaniManager),
				reinterpret_cast<void**>(&g_deserializePaniManagerOriginal), "TrainingSaveStates::DeserializePaniManager") &&
			HookManager::CreateHook(g_anchors.deserializePaniAnime,
				reinterpret_cast<void*>(&HookedDeserializePaniAnime),
				reinterpret_cast<void**>(&g_deserializePaniAnimeOriginal), "TrainingSaveStates::DeserializePaniAnime");

		if (!relocHooked)
		{
			g_anchors.relocationReady = false;
			LOG("TrainingSaveStates: relocation hooks failed, falling back to session-only slots");
		}
	}

	if (!HookManager::CreateHook(g_anchors.serialize,
		reinterpret_cast<void*>(&HookedSerializeBattleState),
		reinterpret_cast<void**>(&g_serializeOriginal), "TrainingSaveStates::SerializeBattleState"))
	{
		sprintf_s(g_status, "could not hook battle state serializer");
		return false;
	}

	if (ResolveResetAnchors())
	{
		if (HookManager::CreateHook(g_anchors.checkResetFn,
			reinterpret_cast<void*>(&HookedCheckTrainingResetInput),
			reinterpret_cast<void**>(&g_resetInputOriginal), "TrainingSaveStates::CheckResetInput"))
		{
			PlayerControl::SetLeverFilter(&IgnoreShortcutDirection);
			LOG("TrainingSaveStates: direction + Reset load state ready (reset=%p fetch=%p)",
				g_anchors.checkResetFn, g_anchors.fetchPadByPlayerFn);
		}
	}

	if (RecordingStates::Resolve())
	{
		HookManager::CreateHook(RecordingStates::ApplyDummySettings(),
			reinterpret_cast<void*>(&HookedApplyDummySettings),
			reinterpret_cast<void**>(&g_applyDummySettingsOriginal), "TrainingSaveStates::ApplyDummySettings");
	}

	EnsureIoWorkerStarted();
	g_installed = true;
	sprintf_s(g_status, g_anchors.relocationReady ? "ready (10 slots, persistent)" : "ready (10 slots, session-only)");
	LOG("TrainingSaveStates: ready (serialize=%p deserialize=%p buffer=%p relocation=%s common=0x%X effectPool=0x%X*%u hudSlots=0x%X)",
		g_anchors.serialize, g_anchors.deserialize, static_cast<void*>(g_anchors.nativeBuffer),
		g_anchors.relocationReady ? "on" : "off",
		static_cast<unsigned>(g_anchors.commonObj),
		static_cast<unsigned>(g_anchors.effectArrayBase),
		g_anchors.effectArrayStride,
		static_cast<unsigned>(g_anchors.hudOverlaySlots));
	return true;
}

bool TrainingSaveStates::IsAvailable()
{
	if (!g_installed || !GameState::IsOfflineTraining())
		return false;

	return PaletteOwner::CharaNumber(0) >= 0 && PaletteOwner::CharaNumber(1) >= 0;
}

void TrainingSaveStates::OnFrame()
{
	if (!g_installed)
		return;

	ParkHooksOutsideTraining();

	if (!IsAvailable())
		return;

	SyncMatchFast();

	const int autoSlot = g_pendingAutoActivateSlot.exchange(kNoSlot, std::memory_order_acq_rel);
	if (autoSlot >= 0)
		ActivateSlotIntoNativeBuffer(autoSlot);

	const int saveSlot = g_pendingSaveSlot.exchange(kNoSlot, std::memory_order_acq_rel);
	if (saveSlot != kNoSlot)
		ExecuteSaveNow(saveSlot);

	const int loadSlot = g_pendingLoadSlot.exchange(kNoSlot, std::memory_order_acq_rel);
	if (loadSlot != kNoSlot)
		ExecuteLoadNow(loadSlot);
}

void TrainingSaveStates::SyncMatch()
{
	if (!IsAvailable())
		return;

	SyncMatchFast();
}

bool TrainingSaveStates::HasSlot(int slot)
{
	return ValidSlot(slot) && (g_slotPresentMask.load(std::memory_order_acquire) & (1u << slot)) != 0;
}

bool TrainingSaveStates::HasSessionSlot(int slot)
{
	return HasSlot(slot);
}

int TrainingSaveStates::SelectedSlot()
{
	return g_selectedSlot.load(std::memory_order_acquire);
}

bool TrainingSaveStates::SelectSlot(int slot)
{
	if (!ValidSlot(slot) || !IsAvailable())
		return false;

	SyncMatchFast();

	{
		std::lock_guard<std::mutex> lock(g_mutex);
		g_userTouchedSlot = true;
		g_pendingAutoActivateSlot.store(kNoSlot, std::memory_order_release);
	}

	g_selectedSlot.store(slot, std::memory_order_release);
	ActivateSlotIntoNativeBuffer(slot);
	return true;
}

bool TrainingSaveStates::StepSlot(int delta)
{
	const int cur = g_selectedSlot.load(std::memory_order_acquire);
	const int next = ((cur + delta) % kSlotCount + kSlotCount) % kSlotCount;
	return SelectSlot(next);
}

bool TrainingSaveStates::RequestSave()
{
	return SaveSlotDirect(g_selectedSlot.load(std::memory_order_acquire));
}

bool TrainingSaveStates::RequestLoad()
{
	return LoadSlotDirect(g_selectedSlot.load(std::memory_order_acquire));
}

bool TrainingSaveStates::SaveSlotDirect(int slot)
{
	if (!IsAvailable() || !ValidSlot(slot))
		return false;

	g_selectedSlot.store(slot, std::memory_order_release);
	g_pendingSaveSlot.store(slot, std::memory_order_release);
	return true;
}

bool TrainingSaveStates::LoadSlotDirect(int slot)
{
	if (!IsAvailable() || !ValidSlot(slot))
		return false;

	g_selectedSlot.store(slot, std::memory_order_release);
	g_pendingLoadSlot.store(slot, std::memory_order_release);
	return true;
}

bool TrainingSaveStates::ClearSlot(int slot)
{
	if (!ValidSlot(slot))
		return false;

	int p1 = -1;
	int p2 = -1;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		p1 = g_matchP1;
		p2 = g_matchP2;
		g_slots[slot].hasDiskFile = false;
		g_slots[slot].hasDiskSnapshot = false;
		g_slots[slot].hasSessionData = false;
		g_slots[slot].sessionId = 0;
		g_slots[slot].diskSnapshot = {};
		g_slots[slot].sessionData.clear();
		g_slots[slot].recording = {};
		UpdateSlotMaskLocked();
	}

	if (p1 >= 0 && p2 >= 0)
	{
		CancelPendingSaveJob(p1, p2, slot);
		DeleteFileA(SlotFilePath(p1, p2, slot).c_str());
	}

	if (g_selectedSlot.load(std::memory_order_acquire) == slot)
		WriteFlag(g_anchors.activeFlag, 0);

	return true;
}

const char* TrainingSaveStates::StatusText()
{
	return g_status;
}
