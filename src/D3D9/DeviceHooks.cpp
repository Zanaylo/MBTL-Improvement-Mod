#include "D3D9/DeviceHooks.h"

#include "Core/interfaces.h"
#include "Core/ProcessTuning.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/D3D9LowLatency.h"
#include "D3D9/Direct3D12/Presenter.h"
#include "D3D9/GraphicsWrapper.h"
#include "D3D9/PresentSkip.h"
#include "D3D9/PresentTuning.h"
#include "D3D9/RenderTargetPool.h"
#include "D3D9/Stage/ScaledDeviceState.h"
#include "D3D9/Stage/ScaledTargets.h"
#include "D3D9/Stage/StageDrawHooks.h"
#include "Game/Display/DisplaySync.h"
#include "Hooks/HookManager.h"

#include <intrin.h>

#include <cstring>
#include <vector>

#define IS_MOD_CALLER() IsInModModule(reinterpret_cast<uintptr_t>(_ReturnAddress()))

namespace {

constexpr int kResetIndex = 16;
constexpr int kPresentIndex = 17;
constexpr int kCreateTextureIndex = 23;
constexpr int kCreateRenderTargetIndex = 28;
constexpr int kCreateDepthStencilSurfaceIndex = 29;
constexpr int kClearIndex = 43;
constexpr int kSetTextureIndex = 65;
constexpr DWORD kScaleCacheMs = 200;
constexpr float kLeastScale = 0.1f;
constexpr float kMostScale = 8.0f;

using Reset_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using Present_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using CreateTexture_t = RenderTargetPool::CreateTexture_t;
using CreateSurface_t = RenderTargetPool::CreateSurface_t;
using Clear_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
using SetTexture_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*);

Reset_t oReset = nullptr;
Present_t oPresent = nullptr;
CreateTexture_t oCreateTexture = nullptr;
CreateSurface_t oCreateRenderTarget = nullptr;
CreateSurface_t oCreateDepthStencilSurface = nullptr;
Clear_t oClear = nullptr;
SetTexture_t oSetTexture = nullptr;

std::vector<IDeviceListener*> g_listeners;
std::vector<IDrawFilter*> g_filters;
IDirect3DDevice9* g_device = nullptr;
PresentSkip g_presentSkip;
HWND g_window = nullptr;
D3DPRESENT_PARAMETERS g_parameters = {};
volatile LONG g_presentCount = 0;
bool g_installed = false;
bool g_gameFullscreen = false;
D3DFORMAT g_gameBackBufferFormat = D3DFMT_UNKNOWN;

void NotifyReady(IDirect3DDevice9* device)
{
	for (IDeviceListener* listener : g_listeners)
		listener->OnDeviceReady(device, g_parameters);
}

void NotifyLost()
{
	for (IDeviceListener* listener : g_listeners)
		listener->OnDeviceLost();
}

void NotifyPresent(IDirect3DDevice9* device)
{
	for (IDeviceListener* listener : g_listeners)
	{
		Profiler::Scope scope(listener->ProfileSection());
		listener->OnPresent(device);
	}
}

HRESULT STDMETHODCALLTYPE HookedReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
{
	if (device != g_device || parameters == nullptr)
		return oReset(device, parameters);

	const D3DPRESENT_PARAMETERS asked = *parameters;
	D3DPRESENT_PARAMETERS plain = asked;
	Presenter::Prepare(plain);

	PresentTuning::Apply(device, *parameters);
	Presenter::Prepare(*parameters);
	NotifyLost();
	D3D9LowLatency::OnDeviceLost();
	RenderTargetPool::OnDeviceLost();
	Presenter::OnDeviceLost();

	HRESULT result = oReset(device, parameters);

	if (FAILED(result) && std::memcmp(&plain, parameters, sizeof(plain)) != 0)
	{
		LOG("Reset refused the tuned parameters (0x%08lX), retrying with the game's own", static_cast<unsigned long>(result));
		*parameters = plain;
		result = oReset(device, parameters);
	}

	if (FAILED(result))
	{
		LOG("Reset failed: 0x%08lX", static_cast<unsigned long>(result));
		return result;
	}

	g_parameters = *parameters;
	g_gameFullscreen = !asked.Windowed;
	if (parameters->hDeviceWindow != nullptr && IsWindow(parameters->hDeviceWindow))
		g_window = parameters->hDeviceWindow;

	LOG("Reset: %ux%u windowed=%d", g_parameters.BackBufferWidth, g_parameters.BackBufferHeight, g_parameters.Windowed);

	if (!asked.Windowed)
		Presenter::CoverMonitor(g_window);

	Presenter::ShowGameItsChoices(*parameters, asked);
	g_gameBackBufferFormat = parameters->BackBufferFormat;
	D3D9LowLatency::OnDeviceReady(device);
	NotifyReady(device);
	return result;
}

HRESULT STDMETHODCALLTYPE HookedClear(IDirect3DDevice9* device, DWORD count, const D3DRECT* rects, DWORD flags,
	D3DCOLOR color, float z, DWORD stencil)
{
	if (device != g_device)
		return oClear(device, count, rects, flags, color, z, stencil);

	rects = ScaledDeviceState::ScaleClearRects(count, rects);

	if ((flags & D3DCLEAR_TARGET) == 0)
		return oClear(device, count, rects, flags, color, z, stencil);

	for (IDrawFilter* filter : g_filters)
		color = filter->OnClear(device, count, flags, color);

	return oClear(device, count, rects, flags, color, z, stencil);
}

HRESULT STDMETHODCALLTYPE HookedSetTexture(IDirect3DDevice9* device, DWORD stage, IDirect3DBaseTexture9* texture)
{
	if (device != g_device)
		return oSetTexture(device, stage, texture);

	for (IDrawFilter* filter : g_filters)
		texture = filter->OnSetTexture(device, stage, texture);

	return oSetTexture(device, stage, texture);
}

HRESULT STDMETHODCALLTYPE HookedCreateTexture(IDirect3DDevice9* device, UINT width, UINT height, UINT levels,
	DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** texture, HANDLE* shared)
{
	if (device != g_device)
		return oCreateTexture(device, width, height, levels, usage, format, pool, texture, shared);

	return ScaledTargets::CreateTexture(IS_MOD_CALLER(), oCreateTexture, device, width, height, levels, usage, format, pool,
		texture, shared);
}

HRESULT STDMETHODCALLTYPE HookedCreateRenderTarget(IDirect3DDevice9* device, UINT width, UINT height, D3DFORMAT format,
	D3DMULTISAMPLE_TYPE multisample, DWORD quality, BOOL lockable, IDirect3DSurface9** surface, HANDLE* shared)
{
	if (device != g_device)
		return oCreateRenderTarget(device, width, height, format, multisample, quality, lockable, surface, shared);

	return ScaledTargets::CreateRenderTarget(IS_MOD_CALLER(), oCreateRenderTarget, device, width, height, format, multisample,
		quality, lockable, surface, shared);
}

HRESULT STDMETHODCALLTYPE HookedCreateDepthStencilSurface(IDirect3DDevice9* device, UINT width, UINT height,
	D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD quality, BOOL discard, IDirect3DSurface9** surface,
	HANDLE* shared)
{
	if (device != g_device)
	{
		return oCreateDepthStencilSurface(device, width, height, format, multisample, quality, discard, surface,
			shared);
	}

	return ScaledTargets::CreateDepthStencil(IS_MOD_CALLER(), oCreateDepthStencilSurface, device, width, height, format,
		multisample, quality, discard, surface, shared);
}

HRESULT STDMETHODCALLTYPE HookedPresent(IDirect3DDevice9* device, const RECT* source, const RECT* destination,
	HWND windowOverride, const RGNDATA* dirty)
{
	if (device != g_device)
		return oPresent(device, source, destination, windowOverride, dirty);

	ProcessTuning::OnGameThread();
	DisplaySync::OnFrame();

	InterlockedIncrement(&g_presentCount);
	NotifyPresent(device);

	if (g_presentSkip.Take(GetTickCount()))
	{
		Profiler::EndPresentFrame();
		return D3D_OK;
	}

	HRESULT result = D3D_OK;

	{
		Profiler::Scope scope(Profiler::Section_PresentDevice);
		DisplaySync::OnPresenting();

		Presenter::SetPrediction(g_settings.predictFrames);

		if (!Presenter::Present(device, g_parameters, g_window))
		{
			result = oPresent(device, source, destination, windowOverride, dirty);
			D3D9LowLatency::AfterPresent(device);
		}
	}

	g_presentSkip.Presented(GetTickCount());

	Profiler::EndPresentFrame();
	DisplaySync::OnPresented();
	return result;
}

}

void DeviceHooks::AddListener(IDeviceListener* listener)
{
	if (listener == nullptr)
		return;

	g_listeners.push_back(listener);
}

void DeviceHooks::AddFilter(IDrawFilter* filter)
{
	if (filter == nullptr)
		return;

	g_filters.push_back(filter);
}

void DeviceHooks::SetPresentSkip(bool (*source)())
{
	g_presentSkip.SetSource(source);
}

bool DeviceHooks::Install(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& parameters, HWND window)
{
	if (g_installed)
	{
		if (device != g_device)
		{
			LOG("Device hooks: ignoring secondary device 0x%p while tracking game device 0x%p",
				static_cast<void*>(device), static_cast<void*>(g_device));
			return false;
		}

		g_parameters = parameters;
		return true;
	}

	if (device == nullptr)
		return false;

	Presenter::OnDeviceLost();

	g_device = device;
	g_parameters = parameters;
	g_window = window != nullptr ? window : parameters.hDeviceWindow;
	GraphicsWrapper::Detect(device);

	void** const vtable = *reinterpret_cast<void***>(device);

	const bool reset = HookManager::CreateAndEnableHook(vtable[kResetIndex], &HookedReset,
		reinterpret_cast<void**>(&oReset), "IDirect3DDevice9::Reset");
	const bool present = HookManager::CreateAndEnableHook(vtable[kPresentIndex], &HookedPresent,
		reinterpret_cast<void**>(&oPresent), "IDirect3DDevice9::Present");

	HookManager::CreateAndEnableHook(vtable[kCreateTextureIndex], &HookedCreateTexture,
		reinterpret_cast<void**>(&oCreateTexture), "IDirect3DDevice9::CreateTexture");
	HookManager::CreateAndEnableHook(vtable[kCreateRenderTargetIndex], &HookedCreateRenderTarget,
		reinterpret_cast<void**>(&oCreateRenderTarget), "IDirect3DDevice9::CreateRenderTarget");
	HookManager::CreateAndEnableHook(vtable[kCreateDepthStencilSurfaceIndex], &HookedCreateDepthStencilSurface,
		reinterpret_cast<void**>(&oCreateDepthStencilSurface), "IDirect3DDevice9::CreateDepthStencilSurface");
	RenderTargetPool::Attach(device);
	ScaledTargets::Attach(device);
	StageDrawHooks::Attach(device);
	D3D9LowLatency::OnDeviceReady(device);

	if (!g_filters.empty())
	{
		HookManager::CreateAndEnableHook(vtable[kClearIndex], &HookedClear, reinterpret_cast<void**>(&oClear),
			"IDirect3DDevice9::Clear");
		HookManager::CreateAndEnableHook(vtable[kSetTextureIndex], &HookedSetTexture,
			reinterpret_cast<void**>(&oSetTexture), "IDirect3DDevice9::SetTexture");
	}

	if (!reset || !present)
	{
		LOG("Device hooks incomplete (reset=%d present=%d), so the overlay stays off", reset, present);
		return false;
	}

	g_installed = true;
	LOG("Device hooks installed on 0x%p, window 0x%p", static_cast<void*>(device), static_cast<void*>(g_window));
	NotifyReady(device);
	return true;
}

bool DeviceHooks::IsInstalled()
{
	return g_installed;
}

void DeviceHooks::SetGameFullscreen(bool fullscreen)
{
	g_gameFullscreen = fullscreen;
}

bool DeviceHooks::IsFullscreen()
{
	return g_parameters.Windowed == FALSE || g_gameFullscreen;
}

void DeviceHooks::SetGameBackBufferFormat(D3DFORMAT format)
{
	g_gameBackBufferFormat = format;
}

D3DFORMAT DeviceHooks::GameBackBufferFormat()
{
	return g_gameBackBufferFormat;
}

IDirect3DDevice9* DeviceHooks::Device()
{
	return g_device;
}

HWND DeviceHooks::Window()
{
	return g_window;
}

const D3DPRESENT_PARAMETERS& DeviceHooks::GetPresentParameters()
{
	return g_parameters;
}

unsigned long DeviceHooks::PresentCount()
{
	return static_cast<unsigned long>(InterlockedCompareExchange(&g_presentCount, 0, 0));
}

float DeviceHooks::OverlayScale()
{
	static float cached = 1.0f;
	static DWORD cachedTick = 0;

	const DWORD now = GetTickCount();
	if (cachedTick != 0 && now - cachedTick < kScaleCacheMs)
		return cached;

	cachedTick = now;
	cached = 1.0f;

	RECT client = {};
	if (g_parameters.BackBufferWidth == 0 || g_window == nullptr || !GetClientRect(g_window, &client) || client.right <= 0)
		return cached;

	const float scale = static_cast<float>(g_parameters.BackBufferWidth) / static_cast<float>(client.right);
	cached = scale > kLeastScale && scale < kMostScale ? scale : 1.0f;
	return cached;
}
