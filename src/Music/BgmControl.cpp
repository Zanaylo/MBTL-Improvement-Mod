#include "Music/BgmControl.h"

#include "Core/logger.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Music/BgmCatalog.h"
#include "Music/BgmLibrary.h"
#include "Music/BgmRules.h"
#include "Music/BgmTable.h"
#include "Music/BgmVolume.h"
#include "Music/LibraryRemap.h"
#include "Training/GameState.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

using PlayBgm_t = int(__fastcall*)(int);
using BgmCommand_t = void(__cdecl*)();

enum Playback
{
	Playback_None,
	Playback_Play,
	Playback_Stop,
	Playback_Release,
	Playback_Reshuffle,
};

struct Pending
{
	Playback playback;
	int id;
	bool volume;
};

constexpr long kUnknownThread = 0;
constexpr int kNoTrack = BgmTable::kNoTrack;
constexpr int kNothingPlayed = 0;
constexpr const char* kPlaybackNames[] = { "do nothing", "play", "stop", "let the game choose", "draw again" };

constexpr const char* kNotInstalled = "not started";
constexpr const char* kNoPlay = "the music player was not found on this game version";
constexpr const char* kHookFailed = "the mod could not attach to the music player";
constexpr const char* kWaiting = "ready. Play and Stop work once the game has played some music";
constexpr const char* kOnPresent = "ready. Play and Stop work right away";
constexpr const char* kOnSceneChange = "ready. Play and Stop take effect on the next screen change";
constexpr const char* kNoCommands = "ready, but Play and Stop take effect on the next screen change";

PlayBgm_t oPlayBgm = nullptr;
BgmCommand_t g_stop = nullptr;
BgmCommand_t g_start = nullptr;

bool g_hooked = false;
std::atomic<const char*> g_status{ kNotInstalled };

volatile long g_pinned = kNoTrack;
volatile long g_pinnedScene = static_cast<long>(SceneWatch::kNone);
volatile long g_playing = kNoTrack;
volatile long g_shuffleAsked = kNoTrack;
volatile long g_shufflePick = kNoTrack;
volatile long g_lastAsked = kNoTrack;
volatile long g_lastPlayed = kNoTrack;
volatile long g_calls = 0;
bool g_inBattle = false;

volatile long g_gameThread = kUnknownThread;
volatile long g_presentThread = kUnknownThread;
volatile long g_threadsDiffer = 0;

volatile long g_queued = 0;
SRWLOCK g_pendingLock = SRWLOCK_INIT;
Pending g_pending = { Playback_None, kNoTrack, false };

SRWLOCK g_reasonLock = SRWLOCK_INIT;
char g_reason[192] = "no music asked for yet";

void UpdateStatus()
{
	if (g_stop == nullptr || g_start == nullptr)
	{
		g_status = kNoCommands;
		return;
	}

	if (g_threadsDiffer != 0)
	{
		g_status = kOnSceneChange;
		return;
	}

	if (g_gameThread == kUnknownThread || g_presentThread == kUnknownThread)
	{
		g_status = kWaiting;
		return;
	}

	g_status = kOnPresent;
}

void CompareThreads()
{
	const long game = g_gameThread;
	const long present = g_presentThread;

	if (game != kUnknownThread && present != kUnknownThread && game != present)
		InterlockedExchange(&g_threadsDiffer, 1);

	UpdateStatus();
}

void NoteGameThread()
{
	const long thread = static_cast<long>(GetCurrentThreadId());
	const long seen = InterlockedCompareExchange(&g_gameThread, thread, kUnknownThread);

	if (seen == kUnknownThread)
	{
		LOG("BgmControl: PlayBgm runs on thread %lu", static_cast<unsigned long>(thread));
		CompareThreads();
		return;
	}

	if (seen == thread || g_threadsDiffer != 0)
		return;

	InterlockedExchange(&g_threadsDiffer, 1);
	LOG("BgmControl: PlayBgm also ran on thread %lu, so Play and Stop from the window wait for the next scene change",
		static_cast<unsigned long>(thread));
	UpdateStatus();
}

void NotePresentThread()
{
	const long thread = static_cast<long>(GetCurrentThreadId());

	if (InterlockedCompareExchange(&g_presentThread, thread, kUnknownThread) != kUnknownThread)
		return;

	LOG("BgmControl: Present runs on thread %lu", static_cast<unsigned long>(thread));
	CompareThreads();
}

void Explain(const char* format, ...)
{
	char text[sizeof(g_reason)] = {};

	va_list arguments;
	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);

	AcquireSRWLockExclusive(&g_reasonLock);
	strncpy_s(g_reason, text, _TRUNCATE);
	ReleaseSRWLockExclusive(&g_reasonLock);
}

const char* SlotName(int id)
{
	const char* const name = BgmTable::DescribeSlot(id);
	return name != nullptr && name[0] != '\0' ? name : "track";
}

int SlotOf(int id)
{
	if (!BgmLibrary::IsLibraryId(id))
		return id;

	const int slot = BgmLibrary::SlotOf(id);
	return slot >= 0 ? slot : BgmLibrary::WindowSlot();
}

void Queue(Playback playback, int id)
{
	AcquireSRWLockExclusive(&g_pendingLock);
	g_pending.playback = playback;
	g_pending.id = id;
	ReleaseSRWLockExclusive(&g_pendingLock);

	InterlockedExchange(&g_queued, 1);
}

Pending TakePending()
{
	AcquireSRWLockExclusive(&g_pendingLock);
	const Pending taken = g_pending;
	g_pending = { Playback_None, kNoTrack, false };
	ReleaseSRWLockExclusive(&g_pendingLock);

	return taken;
}

void Unpin()
{
	InterlockedExchange(&g_pinned, kNoTrack);
}

void Pin(int id)
{
	InterlockedExchange(&g_pinned, id);
	InterlockedExchange(&g_pinnedScene, static_cast<long>(SceneWatch::Current()));
}

void ForgetDraw()
{
	InterlockedExchange(&g_shuffleAsked, kNoTrack);
	InterlockedExchange(&g_shufflePick, kNoTrack);
}

int Shuffled(int asked)
{
	if (asked == g_shuffleAsked && g_shufflePick != kNoTrack)
		return static_cast<int>(g_shufflePick);

	const int picked = BgmCatalog::Pick(static_cast<int>(g_lastPlayed));

	if (picked < 0)
		return asked;

	InterlockedExchange(&g_shuffleAsked, asked);
	InterlockedExchange(&g_shufflePick, picked);
	LOG("BgmControl: the randomizer drew %d for scene %d", picked, asked);
	return picked;
}

int Choose(int asked)
{
	const int pinned = static_cast<int>(g_pinned);

	if (pinned != kNoTrack && !BgmCatalog::ShuffleEnabled())
	{
		Explain("your pick, held over the %s the game asked for", SlotName(asked));
		return pinned;
	}

	if (pinned != kNoTrack)
	{
		LOG("BgmControl: the randomizer is on, so your pick of %d is let go", pinned);
		Unpin();
	}

	if (BgmCatalog::ShuffleEnabled())
	{
		Explain("the randomizer, over the %s the game asked for", SlotName(asked));
		return Shuffled(asked);
	}

	const int resolved = BgmRules::Resolve(asked, GameState::LoadedCharacter(0), GameState::LoadedCharacter(1));

	if (resolved < 0)
	{
		Explain("MBTL's %s", SlotName(asked));
		return asked;
	}

	Explain("a rule of yours on the %s", SlotName(asked));
	return resolved;
}

int StartTrack(int id, int fallback)
{
	int slot = id;

	if (BgmLibrary::IsLibraryId(id))
		slot = BgmLibrary::Bind(id);

	if (slot < 0)
	{
		LOG("BgmControl: %d could not be put in a slot, so %d plays instead", id, fallback);
		return BgmTable::IsValidId(fallback) ? StartTrack(fallback, kNoTrack) : kNothingPlayed;
	}

	BgmVolume::ApplyToSlot(slot, id);
	InterlockedExchange(&g_playing, id);
	InterlockedExchange(&g_lastPlayed, id);
	BgmVolume::SetCurrent(slot, id);

	return oPlayBgm(slot);
}

void Restart(int id)
{
	g_stop();
	StartTrack(id, static_cast<int>(g_lastAsked));
	g_start();
}

void PlayPinned(int id)
{
	Pin(id);
	Explain("your pick, held until the screen changes or you let the game choose");
	Restart(id);
}

void StopNow()
{
	Unpin();
	InterlockedExchange(&g_playing, kNoTrack);
	BgmVolume::SetCurrent(kNoTrack, kNoTrack);
	g_stop();
	Explain("you pressed Stop. Music comes back on the next screen");
}

void GiveBack()
{
	Unpin();

	const int asked = static_cast<int>(g_lastAsked);

	if (!BgmTable::IsValidId(asked))
	{
		Explain("the game picks the music on the next screen");
		return;
	}

	Restart(Choose(asked));
}

void DrawAgain()
{
	ForgetDraw();
	GiveBack();
}

void ApplyVolume()
{
	const int id = BgmControl::Current();

	if (id < 0)
		return;

	const int slot = SlotOf(id);

	BgmVolume::ApplyToSlot(slot, id);
	BgmVolume::SetCurrent(slot, id);
	BgmVolume::ApplyNow();
}

void Execute(const Pending& pending)
{
	switch (pending.playback)
	{
	case Playback_Play:
		PlayPinned(pending.id);
		break;
	case Playback_Stop:
		StopNow();
		break;
	case Playback_Release:
		GiveBack();
		break;
	case Playback_Reshuffle:
		DrawAgain();
		break;
	default:
		break;
	}

	if (pending.volume)
		ApplyVolume();
}

void Adopt(const Pending& pending)
{
	switch (pending.playback)
	{
	case Playback_Play:
		Pin(pending.id);
		break;
	case Playback_Reshuffle:
		Unpin();
		ForgetDraw();
		break;
	case Playback_Stop:
	case Playback_Release:
		Unpin();
		break;
	default:
		break;
	}
}

void AdoptQueued()
{
	if (BgmControl::RunsOnPresent() || InterlockedExchange(&g_queued, 0) == 0)
		return;

	Adopt(TakePending());
}

void ForgetDrawAfterBattle()
{
	const bool inBattle = GameState::IsBattleRunning();
	const bool left = g_inBattle && !inBattle;

	g_inBattle = inBattle;

	if (!left || g_shufflePick == kNoTrack)
		return;

	LOG("BgmControl: the battle is over, so the next match draws a new track instead of %ld", g_shufflePick);
	ForgetDraw();
}

void ReleaseOnSceneChange()
{
	if (g_pinned == kNoTrack)
		return;

	const uint32_t scene = SceneWatch::Current();

	if (scene == SceneWatch::kNone || scene == static_cast<uint32_t>(g_pinnedScene))
		return;

	LOG("BgmControl: the screen changed, so your pick of %ld is let go", g_pinned);
	Unpin();
	BgmControl::Release();
}

int __fastcall HookedPlayBgm(int id)
{
	InterlockedIncrement(&g_calls);
	NoteGameThread();
	AdoptQueued();
	InterlockedExchange(&g_lastAsked, id);

	if (!BgmTable::IsValidId(id))
		return oPlayBgm(id);

	const int chosen = Choose(id);

	LOG("BgmControl: the game asked for %d, playing %d (scene %u, mode %d/%d, teams %d vs %d)", id, chosen,
		SceneWatch::Current(), GameState::Mode(), GameState::SubMode(), GameState::LoadedCharacter(0),
		GameState::LoadedCharacter(1));
	return StartTrack(chosen, id);
}

}

bool BgmControl::Install(uint8_t* play, uint8_t* stop, uint8_t* start)
{
	if (play == nullptr)
	{
		g_status = kNoPlay;
		LOG("BgmControl: %s", kNoPlay);
		return false;
	}

	if (!HookManager::CreateHook(play, reinterpret_cast<void*>(&HookedPlayBgm), reinterpret_cast<void**>(&oPlayBgm),
		"PlayBgm"))
	{
		g_status = kHookFailed;
		LOG("BgmControl: %s", kHookFailed);
		return false;
	}

	g_stop = reinterpret_cast<BgmCommand_t>(stop);
	g_start = reinterpret_cast<BgmCommand_t>(start);
	g_hooked = true;

	UpdateStatus();
	LOG("BgmControl: %s", StatusText());
	return true;
}

bool BgmControl::IsHooked()
{
	return g_hooked;
}

const char* BgmControl::StatusText()
{
	return g_status;
}

const char* BgmControl::GetStatusText()
{
	return StatusText();
}

bool BgmControl::RunsOnPresent()
{
	return g_status == kOnPresent;
}

bool BgmControl::Play(int id)
{
	if (!g_hooked || !BgmLibrary::IsPlayable(id))
	{
		LOG("BgmControl: Play(%d) refused, %s", id, g_hooked ? "there is no track behind that id" : "not hooked");
		return false;
	}

	if (IsSuppressed())
	{
		LOG("BgmControl: Play(%d) refused, the game has BGM switched off", id);
		return false;
	}

	Queue(Playback_Play, id);
	return true;
}

void BgmControl::Stop()
{
	if (!g_hooked)
		return;

	Queue(Playback_Stop, kNoTrack);
}

void BgmControl::Release()
{
	if (!g_hooked)
		return;

	Queue(Playback_Release, kNoTrack);
}

void BgmControl::Reshuffle()
{
	if (!g_hooked)
		return;

	Queue(Playback_Reshuffle, kNoTrack);
}

void BgmControl::RefreshVolume()
{
	if (!g_hooked)
		return;

	AcquireSRWLockExclusive(&g_pendingLock);
	g_pending.volume = true;
	ReleaseSRWLockExclusive(&g_pendingLock);

	InterlockedExchange(&g_queued, 1);
}

void BgmControl::OnPresent()
{
	if (!g_hooked)
		return;

	if (g_presentThread == kUnknownThread)
		NotePresentThread();

	ForgetDrawAfterBattle();
	ReleaseOnSceneChange();

	if (!RunsOnPresent() || InterlockedExchange(&g_queued, 0) == 0)
		return;

	Execute(TakePending());
}

void BgmControl::Remap(const std::vector<std::string>& before, const std::vector<std::string>& after)
{
	const int first = BgmLibrary::kFirstId;

	InterlockedExchange(&g_pinned, LibraryRemap::Id(static_cast<int>(g_pinned), before, after, first));
	InterlockedExchange(&g_playing, LibraryRemap::Id(static_cast<int>(g_playing), before, after, first));
	InterlockedExchange(&g_shufflePick, LibraryRemap::Id(static_cast<int>(g_shufflePick), before, after, first));
}

bool BgmControl::IsPinned()
{
	return g_pinned != kNoTrack;
}

int BgmControl::PinnedId()
{
	return static_cast<int>(g_pinned);
}

int BgmControl::Current()
{
	const int loaded = BgmTable::Playing();

	if (loaded == kNoTrack)
		return kNoTrack;

	const int playing = static_cast<int>(g_playing);

	if (playing == kNoTrack || SlotOf(playing) != loaded)
		return loaded;

	if (BgmLibrary::IsLibraryId(playing) && BgmLibrary::BoundId() != playing)
		return loaded;

	return playing;
}

bool BgmControl::IsSuppressed()
{
	return BgmTable::IsMuted();
}

int BgmControl::GetCharacter(int side)
{
	return GameState::LoadedCharacter(side);
}

int BgmControl::GetLastRequested()
{
	return static_cast<int>(g_lastAsked);
}

int BgmControl::GetLastPlayed()
{
	return static_cast<int>(g_lastPlayed);
}

long BgmControl::CallCount()
{
	return static_cast<long>(g_calls);
}

const char* BgmControl::ReasonText()
{
	static char copy[sizeof(g_reason)] = {};

	AcquireSRWLockShared(&g_reasonLock);
	strncpy_s(copy, g_reason, _TRUNCATE);
	ReleaseSRWLockShared(&g_reasonLock);

	return copy;
}

bool BgmControl::HasPending()
{
	return g_queued != 0;
}

void BgmControl::PendingText(char* out, size_t size)
{
	AcquireSRWLockShared(&g_pendingLock);
	const Pending pending = g_pending;
	ReleaseSRWLockShared(&g_pendingLock);

	const char* const volume = pending.volume ? ", then a volume change" : "";

	if (pending.playback == Playback_Play)
	{
		sprintf_s(out, size, "Waiting to play %d%s", pending.id, volume);
		return;
	}

	sprintf_s(out, size, "Waiting to %s%s", kPlaybackNames[pending.playback], volume);
}

unsigned long BgmControl::GameThread()
{
	return static_cast<unsigned long>(g_gameThread);
}

unsigned long BgmControl::PresentThread()
{
	return static_cast<unsigned long>(g_presentThread);
}
