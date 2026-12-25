#include "Game/Display/DisplaySync.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/DeviceHooks.h"
#include "Game/Display/DelayBias.h"
#include "Game/Display/PhaseStats.h"
#include "Game/Display/PresentPlanner.h"
#include "Game/Display/ScanlineClock.h"
#include "Game/FrameWaitSkip.h"
#include "Game/GameOffsets.h"
#include "Network/SpectatorCatchUp.h"
#include "Network/VersusCatchUp.h"

#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

constexpr double kGameFps = 60.0;
constexpr double kMaxRateMismatch = 0.002;
constexpr double kOnTargetWithinMs = 0.5;
constexpr double kSlowestScanlineReadMs = 0.05;
constexpr double kAnchorRetryEveryMs = 0.25;
constexpr double kAnchorRetryStopsBeforeTargetMs = 2.0;
constexpr int kMaxAnchorTriesPerFrame = 4;
constexpr double kBiasSafetyMs = 1.5;
constexpr double kHybridSpinMarginMs = 1.5;
constexpr double kMaxHybridWaitMs = 20.0;
constexpr double kMillisecondsPerSecond = 1000.0;
constexpr int64_t kHundredNsPerSecond = 10000000;
constexpr int64_t kMaxHalfFrameNs = 8333333;
constexpr int kWorkFramesPerBucket = 60;
constexpr int kMonitorCheckFrames = 60;
constexpr int kReopenAfterFailureFrames = 600;
constexpr int kReportFrames = 600;
constexpr int kPercent = 100;

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

using WaitPassCallback = void(__cdecl*)();

enum class State
{
	Off,
	UnknownGameCode,
	GameClockPaused,
	NoDisplayClock,
	RateMismatch,
	Locking,
};

enum class Readiness
{
	Unchecked,
	Ready,
	Refused,
};

struct GameLimiter
{
	int64_t* windowStart;
	const int64_t* frozenNow;
	const uint32_t* hasQpc;
	WaitPassCallback* passCallback;
};

struct FramePlan
{
	bool planned;
	PresentPlanner::Plan plan;
	int64_t plannedAt;
};

struct RunningStats
{
	int count = 0;
	double sum = 0.0;
	double worst = 0.0;

	void Add(double value)
	{
		++count;
		sum += value;
		if (value > worst)
			worst = value;
	}

	void Clear()
	{
		count = 0;
		sum = 0.0;
		worst = 0.0;
	}

	double Mean() const { return count > 0 ? sum / count : 0.0; }
};

Readiness g_readiness = Readiness::Unchecked;
State g_state = State::Off;
GameLimiter g_game = {};
bool g_armed = false;
volatile LONG g_hybridWait = 0;
bool g_needsAnchor = false;
bool g_clockFailed = false;
int64_t g_nextAnchorTry = 0;
int g_anchorTriesThisFrame = 0;
int64_t g_gamePeriodTicks = 0;
int64_t g_plannedWindowStart = 0;
FramePlan g_framePlan = {};
bool g_hasWaitStart = false;
int64_t g_waitStartedAt = 0;
int64_t g_lastWaitEnd = 0;
bool g_hasLastWaitEnd = false;
bool g_waitEndedThisFrame = false;
int64_t g_releasedAt = 0;
int64_t g_nextTarget = 0;
bool g_hasNextTarget = false;
int g_framesUntilMonitorCheck = 0;
int g_onTargetPercent = 0;
double g_givenBiasMs = 0.0;
double g_activeBiasMs = 0.0;
int g_lastRefreshesPerFrame = 1;
std::atomic<int64_t> g_phaseOffsetNs{ 0 };
bool g_hasReport = false;
RunningStats g_modWorkMs;
RunningStats g_biasMs;
char g_status[160] = "Off.";

int64_t Frequency()
{
	static const int64_t frequency = []
	{
		LARGE_INTEGER value = {};
		QueryPerformanceFrequency(&value);
		return value.QuadPart;
	}();

	return frequency;
}

int64_t Now()
{
	LARGE_INTEGER value = {};
	QueryPerformanceCounter(&value);
	return value.QuadPart;
}

int64_t MsToTicks(double milliseconds)
{
	return static_cast<int64_t>(std::llround(milliseconds * static_cast<double>(Frequency()) / kMillisecondsPerSecond));
}

double TicksToMs(int64_t ticks)
{
	return static_cast<double>(ticks) * kMillisecondsPerSecond / static_cast<double>(Frequency());
}

float ClampedLeadMs()
{
	return (std::max)(1.0f, (std::min)(15.0f, g_settings.displaySyncLeadMs));
}

float ClampedDelayBiasMs()
{
	return (std::max)(0.0f, (std::min)(12.0f, g_settings.displaySyncDelayBiasMs));
}

HANDLE HybridTimer()
{
	static thread_local HANDLE timer = nullptr;

	if (timer == nullptr)
	{
		timer = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_MANUAL_RESET | CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
			TIMER_ALL_ACCESS);
	}

	return timer;
}

void WaitTicksPrecisely(int64_t ticks)
{
	if (ticks <= 0)
		return;

	HANDLE const timer = HybridTimer();
	if (timer == nullptr)
	{
		YieldProcessor();
		return;
	}

	const int64_t freq = Frequency();
	if (freq <= 0)
		return;

	LARGE_INTEGER due = {};
	due.QuadPart = -(ticks * kHundredNsPerSecond / freq);
	if (due.QuadPart >= 0)
		return;

	if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
		WaitForSingleObject(timer, 25);
}

void HybridWaitUntil(int64_t deadline)
{
	const int64_t remaining = deadline - Now();
	const int64_t spinMargin = MsToTicks(kHybridSpinMarginMs);
	const int64_t maxWait = MsToTicks(kMaxHybridWaitMs);

	if (remaining > spinMargin && remaining <= maxWait)
	{
		WaitTicksPrecisely(remaining - spinMargin);
		return;
	}

	YieldProcessor();
}

ScanlineClock& Clock()
{
	static ScanlineClock clock(Frequency(), MsToTicks(kSlowestScanlineReadMs));
	return clock;
}

PresentPlanner& Planner()
{
	static PresentPlanner planner(kMaxRateMismatch);
	return planner;
}

PhaseStats& Stats()
{
	static PhaseStats stats(MsToTicks(kOnTargetWithinMs));
	return stats;
}

DelayBias& Bias()
{
	static DelayBias bias(MsToTicks(kBiasSafetyMs), kWorkFramesPerBucket);
	return bias;
}

bool MatchesSite(uintptr_t siteRva, const uint8_t* prefix, size_t prefixSize, uintptr_t targetRva,
	const uint8_t* suffix, size_t suffixSize)
{
	const uintptr_t base = GetGameBaseAddress();
	if (base == 0)
		return false;

	const size_t total = prefixSize + sizeof(uint32_t) + suffixSize;
	uint8_t actual[16] = {};
	if (total > sizeof(actual))
		return false;

	const uintptr_t addr = base + siteRva;
	if (!IsInGameModule(addr) || !TryReadMemory(actual, reinterpret_cast<const void*>(addr), total))
		return false;

	if (prefixSize > 0 && std::memcmp(actual, prefix, prefixSize) != 0)
		return false;

	uint32_t encodedTarget = 0;
	std::memcpy(&encodedTarget, actual + prefixSize, sizeof(encodedTarget));
	if (encodedTarget != static_cast<uint32_t>(base + targetRva))
		return false;

	return suffixSize == 0 || std::memcmp(actual + prefixSize + sizeof(uint32_t), suffix, suffixSize) == 0;
}

void TakeAnchorWhenDue(int64_t now)
{
	if (!g_needsAnchor || now < g_nextAnchorTry)
		return;

	if (g_anchorTriesThisFrame >= kMaxAnchorTriesPerFrame)
	{
		g_needsAnchor = false;
		return;
	}

	if (g_framePlan.planned && now > g_framePlan.plan.targetTicks - MsToTicks(kAnchorRetryStopsBeforeTargetMs))
		return;

	++g_anchorTriesThisFrame;
	const ScanlineClock::Reading reading = Clock().Sample();
	g_needsAnchor = reading == ScanlineClock::Reading::Unusable;
	g_clockFailed = g_clockFailed || reading == ScanlineClock::Reading::Failed;
	g_nextAnchorTry = now + MsToTicks(kAnchorRetryEveryMs);
}

bool IsNewWait()
{
	return *g_game.windowStart != g_plannedWindowStart && *g_game.frozenNow == 0 && *g_game.hasQpc != 0;
}

int64_t DeadlineFrom(int64_t windowStart)
{
	const int64_t refresh = Clock().Grid().refreshTicks;

	return FrameWaitSkip::TakeSkip() && refresh > 0 ? PresentPlanner::DeadlineAfterSkip(windowStart, refresh)
		: windowStart + g_gamePeriodTicks;
}

void PlanThisFrame()
{
	g_needsAnchor = true;
	g_nextAnchorTry = 0;
	g_anchorTriesThisFrame = 0;
	TakeAnchorWhenDue(Now());

	const int64_t now = Now();
	const int64_t deadline = DeadlineFrom(*g_game.windowStart);
	const PresentPlanner::Plan plan = Planner().Next(now, deadline, g_gamePeriodTicks, Clock().Grid());

	if (plan.verdict == PresentPlanner::Verdict::OnSlot || plan.verdict == PresentPlanner::Verdict::Late)
		*g_game.windowStart = plan.targetTicks - g_gamePeriodTicks;

	g_plannedWindowStart = *g_game.windowStart;
	g_framePlan = { true, plan, now };
}

void __cdecl OnWaitPass()
{
	if (g_armed)
	{
		if (IsNewWait())
			PlanThisFrame();
		else if (g_needsAnchor)
			TakeAnchorWhenDue(Now());
	}
	else if (IsNewWait())
	{
		g_waitStartedAt = Now();
		g_hasWaitStart = true;
		g_plannedWindowStart = *g_game.windowStart;
	}

	if (InterlockedCompareExchange(&g_hybridWait, 0, 0) == 0)
		return;

	if (g_armed && g_needsAnchor)
	{
		YieldProcessor();
		return;
	}

	if (g_gamePeriodTicks <= 0 || *g_game.frozenNow != 0 || *g_game.hasQpc == 0)
	{
		YieldProcessor();
		return;
	}

	HybridWaitUntil(*g_game.windowStart + g_gamePeriodTicks);
}

bool LimiterIsMeasured()
{
	if (g_readiness != Readiness::Unchecked)
		return g_readiness == Readiness::Ready;

	namespace D = GameOffsets::Display;

	static constexpr uint8_t kPassPrefix[] = { 0xA1 };
	static constexpr uint8_t kPassSuffix[] = { 0x85, 0xC0, 0x74, 0x02, 0xFF, 0xD0 };
	static constexpr uint8_t kQpcPrefix[] = { 0x83, 0x3D };
	static constexpr uint8_t kQpcSuffix[] = { 0x00 };
	static constexpr uint8_t kFrozenPrefix[] = { 0x8B, 0x0D };
	static constexpr uint8_t kSubPrefix[] = { 0x2B, 0x0D };
	static constexpr uint8_t kMovPrefix[] = { 0x89, 0x0D };

	const bool ok =
		MatchesSite(D::kSitePassCallback, kPassPrefix, sizeof(kPassPrefix), D::kFrameWaitPassCallback,
			kPassSuffix, sizeof(kPassSuffix)) &&
		MatchesSite(D::kSiteHasQpc, kQpcPrefix, sizeof(kQpcPrefix), D::kFrameWaitHasQpc,
			kQpcSuffix, sizeof(kQpcSuffix)) &&
		MatchesSite(D::kSiteFrozenNow, kFrozenPrefix, sizeof(kFrozenPrefix), D::kFrameWaitFrozenNow, nullptr, 0) &&
		MatchesSite(D::kSiteLoopStartRead, kSubPrefix, sizeof(kSubPrefix), D::kFrameWaitStart, nullptr, 0) &&
		MatchesSite(D::kSiteStartWrite, kMovPrefix, sizeof(kMovPrefix), D::kFrameWaitStart, nullptr, 0);

	if (!ok)
	{
		g_readiness = Readiness::Refused;
		LOG("DisplaySync: frame limiter bytes did not match MBTL 0x0be730, frames keep the game's timing");
		return false;
	}

	const uintptr_t base = GetGameBaseAddress();
	g_game = {
		reinterpret_cast<int64_t*>(base + D::kFrameWaitStart),
		reinterpret_cast<const int64_t*>(base + D::kFrameWaitFrozenNow),
		reinterpret_cast<const uint32_t*>(base + D::kFrameWaitHasQpc),
		reinterpret_cast<WaitPassCallback*>(base + D::kFrameWaitPassCallback),
	};

	if (*g_game.passCallback != nullptr && *g_game.passCallback != &OnWaitPass)
	{
		g_readiness = Readiness::Refused;
		LOG("DisplaySync: the frame wait already calls 0x%p on every pass, frames keep the game's timing",
			reinterpret_cast<void*>(*g_game.passCallback));
		return false;
	}

	g_gamePeriodTicks = static_cast<int64_t>(std::llround(static_cast<double>(Frequency()) / kGameFps));
	g_readiness = Readiness::Ready;
	LOG("DisplaySync: the frame limiter matches MBTL 0x0be730");
	return true;
}

bool GameClockReady()
{
	return g_gamePeriodTicks > 0 && *g_game.hasQpc != 0 && *g_game.frozenNow == 0;
}

bool ClockIsOpen()
{
	if (--g_framesUntilMonitorCheck > 0 && !g_clockFailed)
		return Clock().HasAnchor();

	g_framesUntilMonitorCheck = kMonitorCheckFrames;

	const HWND window = DeviceHooks::Window();
	const HMONITOR monitor = window != nullptr ? MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) : nullptr;

	if (Clock().IsOpenOn(monitor) && !g_clockFailed)
		return Clock().HasAnchor();

	g_clockFailed = false;

	if (!Clock().Open(window))
	{
		g_framesUntilMonitorCheck = kReopenAfterFailureFrames;
		return false;
	}

	LOG("DisplaySync: reading the scanline of a %.3f Hz screen", Clock().RefreshHz());
	return Clock().HasAnchor();
}

void Describe(State state)
{
	switch (state)
	{
	case State::Off:
		sprintf_s(g_status, "Off.");
		break;
	case State::UnknownGameCode:
		sprintf_s(g_status, "Not available for this version of the game.");
		break;
	case State::GameClockPaused:
		sprintf_s(g_status, "Waiting for the game.");
		break;
	case State::NoDisplayClock:
		sprintf_s(g_status, "Windows did not report where the screen is in its refresh.");
		break;
	case State::RateMismatch:
		sprintf_s(g_status, "Your screen runs at %.2f Hz, which cannot show 60 frames evenly.", Clock().RefreshHz());
		break;
	case State::Locking:
		if (!g_hasReport)
			sprintf_s(g_status, "On: lining up with the %.2f Hz screen.", Clock().RefreshHz());
		else if (g_givenBiasMs > 0.0)
			sprintf_s(g_status, "On: %.2f Hz screen, %d%% of frames on time, input read %.1f ms later.",
				Clock().RefreshHz(), g_onTargetPercent, g_givenBiasMs);
		else
			sprintf_s(g_status, "On: %.2f Hz screen, %d%% of frames on time.", Clock().RefreshHz(), g_onTargetPercent);
		break;
	}
}

void ForgetFrames()
{
	g_hasReport = false;
	g_hasLastWaitEnd = false;
	g_waitEndedThisFrame = false;
	g_hasNextTarget = false;
	g_hasWaitStart = false;
	g_framePlan = {};
	Stats().Clear();
	Bias().Clear();
	g_modWorkMs.Clear();
	g_biasMs.Clear();
	g_activeBiasMs = 0.0;
}

void Enter(State state)
{
	if (state == g_state)
		return;

	const bool wasLocking = g_state == State::Locking;
	g_state = state;
	Describe(state);
	LOG("DisplaySync: %s", g_status);

	if (wasLocking)
		ForgetFrames();
}

void RemoveCallback()
{
	if (g_game.passCallback == nullptr || *g_game.passCallback != &OnWaitPass)
		return;

	*g_game.passCallback = nullptr;
	LOG("DisplaySync: the frame wait no longer calls the mod");
}

void InstallCallback()
{
	if (*g_game.passCallback == &OnWaitPass)
		return;

	*g_game.passCallback = &OnWaitPass;
	LOG("DisplaySync: the frame wait now calls the mod on every pass");
}

void Stop(State state, bool keepCallback)
{
	g_armed = false;
	Enter(state);

	if (state == State::Off && !keepCallback)
	{
		g_releasedAt = 0;
		g_activeBiasMs = 0.0;
		RemoveCallback();
	}
}

State Follow(PresentPlanner::Verdict verdict)
{
	switch (verdict)
	{
	case PresentPlanner::Verdict::NoClock:
		return State::NoDisplayClock;
	case PresentPlanner::Verdict::RateMismatch:
		return State::RateMismatch;
	default:
		return State::Locking;
	}
}

void Report()
{
	const PhaseStats& stats = Stats();

	if (stats.Frames() < kReportFrames)
		return;

	g_onTargetPercent = stats.Locked() * kPercent / stats.Frames();
	g_givenBiasMs = g_biasMs.Mean();
	g_hasReport = true;
	Describe(State::Locking);

	static bool s_loggedFirst = false;
	const bool noteworthy = !s_loggedFirst || stats.Late() > 3 || g_onTargetPercent < 95;
	s_loggedFirst = true;

	if (noteworthy)
	{
		LOG("DisplaySync: %d frames, %d late, %d%% within %.1f ms of the slot (worst %.2f ms), game work worst %.2f ms, "
			"mod work mean %.2f worst %.2f ms, input bias asked %.1f given %.2f ms, screen %.3f Hz, lead %.1f ms",
			stats.Frames(), stats.Late(), g_onTargetPercent, kOnTargetWithinMs, TicksToMs(stats.WorstAbsTicks()),
			TicksToMs(Bias().WorstWorkTicks()), g_modWorkMs.Mean(), g_modWorkMs.worst, ClampedDelayBiasMs(),
			g_givenBiasMs, Clock().RefreshHz(), ClampedLeadMs());
	}

	Stats().Clear();
	g_modWorkMs.Clear();
	g_biasMs.Clear();
}

void AddWork(int64_t workStartedTicks)
{
	if (g_releasedAt == 0)
		return;

	const int64_t work = workStartedTicks - g_releasedAt;
	if (work >= 0)
		Bias().AddWork(work);
}

void CountLateFrame()
{
	if (g_state != State::Locking)
		return;

	AddWork(Now());
	Stats().AddLate();
	Report();
}

void CountPlannedFrame(const FramePlan& frame, int64_t waitEnd)
{
	Enter(Follow(frame.plan.verdict));

	if (g_state != State::Locking)
		return;

	AddWork(frame.plannedAt);

	if (frame.plan.verdict == PresentPlanner::Verdict::Late)
	{
		Stats().AddLate();
		Report();
		return;
	}

	g_nextTarget = frame.plan.targetTicks + frame.plan.refreshesPerFrame * Clock().Grid().refreshTicks;
	g_lastRefreshesPerFrame = frame.plan.refreshesPerFrame > 0 ? frame.plan.refreshesPerFrame : 1;
	g_hasNextTarget = true;
	Stats().Add(waitEnd - frame.plan.targetTicks);
	Report();
}

void CountStandaloneWait()
{
	const bool hadWaitStart = g_hasWaitStart;
	const int64_t waitStartedAt = g_waitStartedAt;
	g_hasWaitStart = false;
	g_hasNextTarget = false;

	const int64_t waitEnd = *g_game.windowStart;
	g_waitEndedThisFrame = !g_hasLastWaitEnd || waitEnd != g_lastWaitEnd;

	if (!g_waitEndedThisFrame)
		return;

	const bool hadPreviousWait = g_hasLastWaitEnd;
	g_lastWaitEnd = waitEnd;
	g_hasLastWaitEnd = true;

	if (hadWaitStart)
		AddWork(waitStartedAt);
	else if (hadPreviousWait)
		AddWork(Now());

	g_nextTarget = waitEnd + g_gamePeriodTicks;
	g_hasNextTarget = true;
}

void CountFrame()
{
	const FramePlan frame = g_framePlan;
	g_framePlan.planned = false;
	g_hasWaitStart = false;
	g_hasNextTarget = false;

	const int64_t waitEnd = *g_game.windowStart;
	g_waitEndedThisFrame = !g_hasLastWaitEnd || waitEnd != g_lastWaitEnd;

	if (!g_waitEndedThisFrame)
		return;

	const bool hadPreviousWait = g_hasLastWaitEnd;
	g_lastWaitEnd = waitEnd;
	g_hasLastWaitEnd = true;

	if (frame.planned)
	{
		CountPlannedFrame(frame, waitEnd);
		return;
	}

	if (hadPreviousWait)
		CountLateFrame();
}

int64_t SpinUntil(int64_t deadline)
{
	int64_t now = Now();

	if (InterlockedCompareExchange(&g_hybridWait, 0, 0) != 0)
	{
		const int64_t spinMargin = MsToTicks(kHybridSpinMarginMs);
		const int64_t remaining = deadline - now;

		if (remaining > spinMargin && remaining <= MsToTicks(kMaxHybridWaitMs))
		{
			WaitTicksPrecisely(remaining - spinMargin);
			now = Now();
		}
	}

	while (now < deadline)
	{
		YieldProcessor();
		now = Now();
	}

	return now;
}

}

void DisplaySync::OnFrame()
{
	const bool safe = !Compat::SafeMode();
	const int64_t phaseOffsetNs = g_phaseOffsetNs.load(std::memory_order_relaxed);
	const bool wantSync = (g_settings.displaySync || phaseOffsetNs != 0) && safe;
	const bool wantHybrid = g_settings.hybridFrameWait && safe;
	const bool wantBias = ClampedDelayBiasMs() > 0.0f && safe;
	const bool needCallback = wantSync || wantHybrid || wantBias;

	if (!needCallback)
	{
		InterlockedExchange(&g_hybridWait, 0);
		Stop(State::Off, false);
		return;
	}

	if (!LimiterIsMeasured())
	{
		InterlockedExchange(&g_hybridWait, 0);
		Stop(wantSync ? State::UnknownGameCode : State::Off, false);
		return;
	}

	if (!GameClockReady())
	{
		InterlockedExchange(&g_hybridWait, 0);
		Stop(wantSync ? State::GameClockPaused : State::Off, false);
		return;
	}

	InterlockedExchange(&g_hybridWait, wantHybrid ? 1 : 0);
	InstallCallback();

	if (!wantSync)
	{
		Stop(State::Off, true);
		if (wantBias)
			CountStandaloneWait();
		return;
	}

	if (!ClockIsOpen())
	{
		Stop(State::NoDisplayClock, wantHybrid || wantBias);
		if (wantBias)
			CountStandaloneWait();
		return;
	}

	Planner().SetLeadTicks(MsToTicks(g_settings.displaySync ? ClampedLeadMs() : 0.0f));
	Planner().SetPhaseOffsetTicks(MsToTicks(static_cast<double>(phaseOffsetNs) / 1000000.0));
	CountFrame();
	g_armed = true;
}

void DisplaySync::OnPresenting()
{
	if (g_state != State::Locking || !g_waitEndedThisFrame)
		return;

	g_modWorkMs.Add(TicksToMs(Now() - g_lastWaitEnd));
}

void DisplaySync::OnPresented()
{
	const int64_t now = Now();
	const float requestedMs = ClampedDelayBiasMs();

	if (Compat::SafeMode() || requestedMs <= 0.0f || !g_hasNextTarget || SpectatorCatchUp::IsCatchingUp() ||
		VersusCatchUp::IsHurrying())
	{
		g_activeBiasMs = 0.0;
		g_releasedAt = now;
		return;
	}

	const int64_t bias = Bias().Allowed(MsToTicks(requestedMs), g_nextTarget - now);
	const double biasMs = TicksToMs(bias);
	g_activeBiasMs = biasMs;
	g_biasMs.Add(biasMs);
	g_releasedAt = SpinUntil(now + bias);
}

void DisplaySync::Shutdown()
{
	g_phaseOffsetNs.store(0, std::memory_order_relaxed);
	InterlockedExchange(&g_hybridWait, 0);
	g_armed = false;
	g_activeBiasMs = 0.0;
	RemoveCallback();
	Clock().Close();
}

bool DisplaySync::GetTimingInfo(double& outRefreshHz, int& outRefreshesPerFrame)
{
	if (!LimiterIsMeasured())
		return false;

	if (g_state == State::Locking)
	{
		outRefreshHz = Clock().RefreshHz();
		outRefreshesPerFrame = g_lastRefreshesPerFrame;
		return outRefreshHz > 0.0;
	}

	if (!ClockIsOpen())
		return false;

	const PresentPlanner::Plan probe = Planner().Next(Now(), Now() + g_gamePeriodTicks, g_gamePeriodTicks, Clock().Grid());
	if (probe.verdict != PresentPlanner::Verdict::OnSlot && probe.verdict != PresentPlanner::Verdict::Late)
		return false;

	outRefreshHz = Clock().RefreshHz();
	outRefreshesPerFrame = probe.refreshesPerFrame;
	return outRefreshHz > 0.0 && outRefreshesPerFrame >= 2;
}

void DisplaySync::SetPhaseOffsetNs(int64_t offsetNs)
{
	if (offsetNs > kMaxHalfFrameNs)
		offsetNs = kMaxHalfFrameNs;
	else if (offsetNs < -kMaxHalfFrameNs)
		offsetNs = -kMaxHalfFrameNs;

	g_phaseOffsetNs.store(offsetNs, std::memory_order_relaxed);
}

double DisplaySync::ActiveBiasMs()
{
	return g_activeBiasMs;
}

const char* DisplaySync::GetStatusText()
{
	return g_status;
}
