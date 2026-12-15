#include "Network/RollbackStats.h"

#include "Core/Profiler.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Network/GgpoLogCapture.h"
#include "Network/NetLink.h"
#include "Network/NetLog.h"
#include "Network/NetcodeMap.h"
#include "Network/NetplayMap.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

namespace {

RollbackStats::Sample g_live[RollbackStats::kLiveSamples] = {};
int g_liveCount = 0;
int g_liveNext = 0;

RollbackStats::Sample g_start[RollbackStats::kStartSamples] = {};
int g_startCount = 0;
bool g_startArmed = false;

RollbackStats::Sample g_latest = {};

bool g_active = false;
bool g_wasActive = false;

LARGE_INTEGER g_frequency = {};
LARGE_INTEGER g_lastTick = {};
LARGE_INTEGER g_rateAnchor = {};
int g_rateAnchorResimulated = 0;
float g_resimulatedPerSecond = 0.0f;
int g_baseSaved = 0;
int g_baseFrame = 0;

char g_status[128] = "no netplay";

constexpr float kSlowFrameMs = 20.0f;
constexpr int kSummaryBytes = 1024;
constexpr float kSecondMs = 1000.0f;

bool g_profilerLent = false;
int g_slowFrames = 0;
float g_worstFrameMs = 0.0f;
float g_peakResimulatedPerSecond = 0.0f;

struct Second
{
	LARGE_INTEGER since;
	int netplayFrame;
	int resimulated;
	int presented;
	float worstFrameMs;
};

Second g_second = {};

int ReadInt(uintptr_t address, int fallback = 0)
{
	int value = fallback;
	return address != 0 && TryRead(address, value) ? value : fallback;
}

bool IsNetplayRunning()
{
	const uintptr_t flag = NetcodeMap::Addresses().active;
	uint8_t active = 0;

	return NetLink::Current().session != 0 && flag != 0 && TryRead(flag, active) && active != 0;
}

void PushLive(const RollbackStats::Sample& sample)
{
	g_live[g_liveNext] = sample;
	g_liveNext = (g_liveNext + 1) % RollbackStats::kLiveSamples;

	if (g_liveCount < RollbackStats::kLiveSamples)
		++g_liveCount;
}

void PushStart(const RollbackStats::Sample& sample)
{
	if (!g_startArmed || g_startCount >= RollbackStats::kStartSamples)
		return;

	g_start[g_startCount] = sample;
	++g_startCount;
}

float ElapsedSeconds(const LARGE_INTEGER& from, const LARGE_INTEGER& to)
{
	if (g_frequency.QuadPart == 0)
		return 0.0f;

	return static_cast<float>(
		static_cast<double>(to.QuadPart - from.QuadPart) /
		static_cast<double>(g_frequency.QuadPart));
}

void OnNetplayStarted()
{
	g_startCount = 0;
	g_startArmed = true;
	g_rateAnchorResimulated = 0;
	g_slowFrames = 0;
	g_worstFrameMs = 0.0f;
	g_peakResimulatedPerSecond = 0.0f;
	QueryPerformanceCounter(&g_rateAnchor);
	g_baseSaved = ReadInt(NetplayMap::Addresses().savedFrames);
	g_baseFrame = ReadInt(NetplayMap::Addresses().netplayFrame);
	g_latest = {};
	g_second = {};

	g_profilerLent = !Profiler::IsEnabled();

	if (g_profilerLent)
		Profiler::SetEnabled(true);

	Profiler::Reset();

	LOG("RollbackStats: netplay started, profiling the whole match, the start graph keeps the first %d frames",
		RollbackStats::kStartSamples);
}

void OnNetplayEnded()
{
	char summary[kSummaryBytes] = {};
	Profiler::BuildSummary(summary, sizeof(summary));

	LOG("RollbackStats: netplay ended after %d frames, %d frame(s) re-simulated (%.2f per frame), peak %.1f "
		"re-simulated per second, %d frame(s) over %.0f ms, worst %.1f ms, last ping %d ms", g_latest.frame,
		g_latest.resimulated, g_latest.frame > 0 ? static_cast<double>(g_latest.resimulated) / g_latest.frame : 0.0,
		g_peakResimulatedPerSecond, g_slowFrames, kSlowFrameMs, g_worstFrameMs, g_latest.ping);

	LOG("%s", summary);

	if (!g_profilerLent)
		return;

	g_profilerLent = false;
	Profiler::SetEnabled(false);
}

int ResimulatedSince(int frame)
{
	const uintptr_t saves = NetplayMap::Addresses().savedFrames;
	int saved = 0;

	if (saves == 0 || !TryRead(saves, saved))
		return g_latest.resimulated;

	const int resimulated = (saved - g_baseSaved) - (frame - g_baseFrame);

	return resimulated < g_latest.resimulated ? g_latest.resimulated : resimulated;
}

void Track(const RollbackStats::Sample& sample)
{
	if (sample.frameMs > kSlowFrameMs)
		++g_slowFrames;

	if (sample.frameMs > g_worstFrameMs)
		g_worstFrameMs = sample.frameMs;

	if (sample.resimulatedPerSecond > g_peakResimulatedPerSecond)
		g_peakResimulatedPerSecond = sample.resimulatedPerSecond;
}

void LogSecond(const RollbackStats::Sample& sample, const LARGE_INTEGER& now)
{
	if (!NetLog::IsEnabled())
		return;

	if (g_second.since.QuadPart == 0)
		g_second = { now, sample.frame, sample.resimulated, 0, 0.0f };

	++g_second.presented;

	if (sample.frameMs > g_second.worstFrameMs)
		g_second.worstFrameMs = sample.frameMs;

	if (ElapsedSeconds(g_second.since, now) * kSecondMs < kSecondMs)
		return;

	const NetcodeAddresses& at = NetcodeMap::Addresses();

	NetLog::Write("second: frames %d, worst %.1f ms, ping %d ms, pending %d, behind %d/%d, netplay +%d resim +%d "
		"pace %d/%d", g_second.presented, g_second.worstFrameMs, sample.ping, sample.sendQueue,
		sample.localFramesBehind, sample.remoteFramesBehind, sample.frame - g_second.netplayFrame,
		sample.resimulated - g_second.resimulated, ReadInt(at.pendingHolds), ReadInt(at.holdLevel));
	GgpoLogCapture::ReportSecond();
	g_second = { now, sample.frame, sample.resimulated, 0, 0.0f };
}

}

void RollbackStats::Update()
{
	if (g_frequency.QuadPart == 0)
		QueryPerformanceFrequency(&g_frequency);

	LARGE_INTEGER now = {};
	QueryPerformanceCounter(&now);

	g_active = IsNetplayRunning();

	if (g_active && !g_wasActive)
		OnNetplayStarted();

	if (!g_active && g_wasActive)
		OnNetplayEnded();

	g_wasActive = g_active;

	if (!g_active)
	{
		strncpy_s(g_status, "no netplay", _TRUNCATE);
		g_resimulatedPerSecond = 0.0f;
		g_lastTick = now;
		return;
	}

	Sample sample = {};

	sample.frame = ReadInt(NetplayMap::Addresses().netplayFrame);
	sample.resimulated = ResimulatedSince(sample.frame);

	const float sinceAnchor = ElapsedSeconds(g_rateAnchor, now);
	if (sinceAnchor >= 0.5f)
	{
		g_resimulatedPerSecond =
			static_cast<float>(sample.resimulated - g_rateAnchorResimulated) / sinceAnchor;
		g_rateAnchor = now;
		g_rateAnchorResimulated = sample.resimulated;
	}

	sample.resimulatedPerSecond = g_resimulatedPerSecond;

	if (g_lastTick.QuadPart != 0)
		sample.frameMs = ElapsedSeconds(g_lastTick, now) * 1000.0f;

	g_lastTick = now;

	const NetLink::Snapshot& link = NetLink::Current();

	if (link.hasPeer)
	{
		sample.ping = link.peer.ping;
		sample.localFramesBehind = link.peer.localBehind;
		sample.remoteFramesBehind = link.peer.remoteBehind;
		sample.sendQueue = link.peer.pending;
		sample.kbpsSent = link.peer.kbps;

		sprintf_s(g_status, "frame %d, %d re-simulated, %d ms", sample.frame, sample.resimulated, sample.ping);
	}
	else
	{
		sprintf_s(g_status, "frame %d, %d re-simulated, no peer", sample.frame, sample.resimulated);
	}

	Track(sample);

	g_latest = sample;
	PushLive(sample);
	PushStart(sample);
	LogSecond(sample, now);
}

bool RollbackStats::IsNetplayActive()
{
	return g_active;
}

int RollbackStats::GetFrame()
{
	return g_latest.frame;
}

int RollbackStats::GetResimulatedTotal()
{
	return g_latest.resimulated;
}

float RollbackStats::GetResimulatedPerSecond()
{
	return g_resimulatedPerSecond;
}

const RollbackStats::Sample& RollbackStats::GetLatest()
{
	return g_latest;
}

int RollbackStats::LiveCount()
{
	return g_liveCount;
}

const RollbackStats::Sample& RollbackStats::Live(int index)
{
	if (index < 0 || index >= g_liveCount)
		return g_latest;

	const int oldest = (g_liveNext - g_liveCount + kLiveSamples) % kLiveSamples;
	return g_live[(oldest + index) % kLiveSamples];
}

int RollbackStats::StartCount()
{
	return g_startCount;
}

const RollbackStats::Sample& RollbackStats::Start(int index)
{
	if (index < 0 || index >= g_startCount)
		return g_latest;

	return g_start[index];
}

bool RollbackStats::StartCaptureComplete()
{
	return g_startCount >= kStartSamples;
}

void RollbackStats::ClearStartCapture()
{
	g_startCount = 0;
	g_startArmed = true;
}

const char* RollbackStats::GetStatusText()
{
	return g_status;
}
