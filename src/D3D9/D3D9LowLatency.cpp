#include "D3D9/D3D9LowLatency.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "D3D9/Direct3D12/Direct3D12.h"

#include <Windows.h>

namespace {

constexpr double kTimeoutMs = 10.0;

IDirect3DQuery9* g_query = nullptr;
bool g_unsupported = false;
double g_lastWaitMs = 0.0;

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

bool Enabled()
{
	return g_settings.d3d9LowLatency && !Compat::SafeMode() && !Direct3D12::IsRunning();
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
	if (g_query != nullptr)
	{
		g_query->Release();
		g_query = nullptr;
	}

	g_lastWaitMs = 0.0;
}

void D3D9LowLatency::AfterPresent(IDirect3DDevice9* device)
{
	if (!Enabled())
	{
		g_lastWaitMs = 0.0;
		return;
	}

	EnsureQuery(device);
	if (g_query == nullptr)
		return;

	if (FAILED(g_query->Issue(D3DISSUE_END)))
		return;

	const int64_t start = Now();
	const int64_t deadline = start + static_cast<int64_t>(kTimeoutMs * static_cast<double>(Frequency()) / 1000.0);

	while (g_query->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE)
	{
		if (Now() >= deadline)
			break;

		YieldProcessor();
	}

	g_lastWaitMs = static_cast<double>(Now() - start) * 1000.0 / static_cast<double>(Frequency());
}

bool D3D9LowLatency::IsActive()
{
	return Enabled() && g_query != nullptr;
}

double D3D9LowLatency::LastWaitMs()
{
	return g_lastWaitMs;
}
