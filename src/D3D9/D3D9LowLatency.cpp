#include "D3D9/D3D9LowLatency.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "D3D9/Direct3D11/Direct3D11.h"
#include "D3D9/Direct3D12/Direct3D12.h"
#include "D3D9/GpuSyncGuard.h"

#include <Windows.h>

namespace {

constexpr double kTimeoutMs = 10.0;

IDirect3DQuery9* g_query = nullptr;
bool g_unsupported = false;
double g_lastWaitMs = 0.0;
int64_t g_lastFrameEnd = 0;
GpuSyncGuard g_guard;

int64_t Frequency()
{
	static const int64_t freq = []
	{
		LARGE_INTEGER value = {};
		QueryPerformanceFrequency(&value);
		return value.QuadPart;
	}();
	return freq;
}

int64_t Now()
{
	LARGE_INTEGER value = {};
	QueryPerformanceCounter(&value);
	return value.QuadPart;
}

double TicksToMs(int64_t ticks)
{
	return static_cast<double>(ticks) * 1000.0 / static_cast<double>(Frequency());
}

bool Enabled()
{
	return g_settings.d3d9LowLatency && !Compat::SafeMode() && !Direct3D11::IsRunning() && !Direct3D12::IsRunning();
}

void EnsureQuery(IDirect3DDevice9* device)
{
	if (g_query != nullptr || g_unsupported || device == nullptr)
		return;

	const HRESULT result = device->CreateQuery(D3DQUERYTYPE_EVENT, &g_query);
	if (FAILED(result) || g_query == nullptr)
	{
		g_unsupported = true;
		LOG("D3D9LowLatency: D3DQUERYTYPE_EVENT unavailable (0x%08lX)", static_cast<unsigned long>(result));
		return;
	}

	LOG("D3D9LowLatency: D3D9 GPU event sync active (caps render queue to 1 frame)");
}

void ReleaseQuery()
{
	if (g_query != nullptr)
	{
		g_query->Release();
		g_query = nullptr;
	}

	g_lastWaitMs = 0.0;
	g_lastFrameEnd = 0;
}

void JudgeWait(int64_t frameEnd, bool timedOut)
{
	const double frameMs = g_lastFrameEnd != 0 ? TicksToMs(frameEnd - g_lastFrameEnd) : 0.0;
	g_lastFrameEnd = frameEnd;
	g_guard.AddFrame(g_lastWaitMs, frameMs, timedOut);

	if (!g_guard.GaveUp())
		return;

	LOG("D3D9LowLatency: turned off until the next device reset, the GPU wait slows the game down (last wait %.2f ms%s, "
		"last frame %.2f ms)", g_lastWaitMs, timedOut ? ", timed out" : "", frameMs);
	ReleaseQuery();
}

}

void D3D9LowLatency::OnDeviceReady(IDirect3DDevice9* device)
{
	OnDeviceLost();
	g_unsupported = false;

	if (Enabled())
		EnsureQuery(device);
}

void D3D9LowLatency::OnDeviceLost()
{
	ReleaseQuery();
	g_guard.Reset();
}

void D3D9LowLatency::AfterPresent(IDirect3DDevice9* device)
{
	if (!Enabled())
	{
		OnDeviceLost();
		return;
	}

	if (g_guard.GaveUp())
		return;

	EnsureQuery(device);
	if (g_query == nullptr)
		return;

	if (FAILED(g_query->Issue(D3DISSUE_END)))
		return;

	const int64_t start = Now();
	const int64_t deadline = start + static_cast<int64_t>(kTimeoutMs * static_cast<double>(Frequency()) / 1000.0);

	bool timedOut = false;

	// On one player's PC in exclusive fullscreen this query never signalled within the timeout: every Present took
	// 10.07 ms (p99 10.13) and matches ran at 55 fps.
	while (g_query->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE)
	{
		timedOut = Now() >= deadline;
		if (timedOut)
			break;

		YieldProcessor();
	}

	const int64_t end = Now();
	g_lastWaitMs = TicksToMs(end - start);
	JudgeWait(end, timedOut);
}

bool D3D9LowLatency::IsActive()
{
	return Enabled() && g_query != nullptr;
}

bool D3D9LowLatency::GaveUp()
{
	return Enabled() && g_guard.GaveUp();
}

double D3D9LowLatency::LastWaitMs()
{
	return g_lastWaitMs;
}
