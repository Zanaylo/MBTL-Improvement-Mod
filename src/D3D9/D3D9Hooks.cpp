#include "D3D9/D3D9Hooks.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/D3D9Proxy.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/Direct3D11/Direct3D11.h"
#include "D3D9/Direct3D12/Direct3D12.h"
#include "D3D9/Direct3D12/Presenter.h"
#include "D3D9/PresentTuning.h"
#include "D3D9/WrapperRuntime.h"
#include "Hooks/HookManager.h"

#include <intrin.h>

#include <cstring>

namespace {

constexpr int kCreateDeviceIndex = 16;

using Direct3DCreate9_t = IDirect3D9*(WINAPI*)(UINT);
using Direct3DCreate9Ex_t = HRESULT(WINAPI*)(UINT, IDirect3D9Ex**);
using CreateDevice_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD,
	D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);

Direct3DCreate9_t oDirect3DCreate9 = nullptr;
Direct3DCreate9Ex_t oDirect3DCreate9Ex = nullptr;
CreateDevice_t oCreateDevice = nullptr;
bool g_createDeviceHooked = false;

bool IsTinyProbeRequest(const D3DPRESENT_PARAMETERS* parameters)
{
	return parameters != nullptr &&
		parameters->BackBufferWidth > 0 && parameters->BackBufferWidth < 320 &&
		parameters->BackBufferHeight > 0 && parameters->BackBufferHeight < 240;
}

HRESULT STDMETHODCALLTYPE HookedCreateDevice(IDirect3D9* self, UINT adapter, D3DDEVTYPE type, HWND focus,
	DWORD behavior, D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device)
{
	if (DeviceHooks::IsInstalled() ||
		(!IsInGameModule(reinterpret_cast<uintptr_t>(_ReturnAddress())) && IsTinyProbeRequest(parameters)))
	{
		const HRESULT secondary = oCreateDevice(self, adapter, type, focus, behavior, parameters, device);
		LOG("CreateDevice: secondary device left untouched (0x%08lX, device=0x%p, focus=0x%p, %ux%u, tracking=0x%p)",
			static_cast<unsigned long>(secondary),
			device != nullptr ? static_cast<void*>(*device) : nullptr,
			static_cast<void*>(focus),
			parameters != nullptr ? parameters->BackBufferWidth : 0,
			parameters != nullptr ? parameters->BackBufferHeight : 0,
			static_cast<void*>(DeviceHooks::Device()));
		return secondary;
	}

	if (parameters == nullptr)
		return oCreateDevice(self, adapter, type, focus, behavior, parameters, device);

	const D3DPRESENT_PARAMETERS asked = *parameters;
	D3DPRESENT_PARAMETERS plain = asked;
	Presenter::Prepare(plain);

	PresentTuning::Apply(self, adapter, *parameters);
	Presenter::Prepare(*parameters);

	HRESULT result = oCreateDevice(self, adapter, type, focus, behavior, parameters, device);

	if (FAILED(result) && std::memcmp(&plain, parameters, sizeof(plain)) != 0)
	{
		LOG("CreateDevice refused the tuned parameters (0x%08lX), retrying with the game's own", static_cast<unsigned long>(result));
		*parameters = plain;
		result = oCreateDevice(self, adapter, type, focus, behavior, parameters, device);
	}

	if (FAILED(result) && parameters->MultiSampleType != D3DMULTISAMPLE_NONE)
	{
		parameters->MultiSampleType = D3DMULTISAMPLE_NONE;
		parameters->MultiSampleQuality = 0;
		result = oCreateDevice(self, adapter, type, focus, behavior, parameters, device);
		LOG("CreateDevice without back buffer multisampling: 0x%08lX", static_cast<unsigned long>(result));
	}

	if (FAILED(result) || device == nullptr || *device == nullptr)
	{
		LOG("CreateDevice failed: 0x%08lX", static_cast<unsigned long>(result));
		return result;
	}

	LOG("CreateDevice: %ux%u windowed=%d format=%d focus=0x%p", parameters->BackBufferWidth,
		parameters->BackBufferHeight, parameters->Windowed, parameters->BackBufferFormat, static_cast<void*>(focus));

	DeviceHooks::SetGameFullscreen(!asked.Windowed);
	DeviceHooks::Install(*device, *parameters, focus);

	if (!asked.Windowed)
		Presenter::CoverMonitor(DeviceHooks::Window());

	Presenter::ShowGameItsChoices(*parameters, asked);
	DeviceHooks::SetGameBackBufferFormat(parameters->BackBufferFormat);
	return result;
}

Direct3DCreate9_t Creator()
{
	static const HMODULE wrapper = WrapperRuntime::Load();

	return wrapper == nullptr ? oDirect3DCreate9
		: reinterpret_cast<Direct3DCreate9_t>(GetProcAddress(wrapper, "Direct3DCreate9"));
}

IDirect3D9* WINAPI HookedDirect3DCreate9(UINT sdkVersion)
{
	IDirect3D9* d3d9 = Direct3D12::CreateDirect3D9(sdkVersion);

	if (d3d9 == nullptr)
		d3d9 = Direct3D11::CreateDirect3D9(sdkVersion, oDirect3DCreate9);

	if (d3d9 == nullptr)
		d3d9 = Creator()(sdkVersion);

	LOG("Direct3DCreate9(sdk %u) -> 0x%p", sdkVersion, static_cast<void*>(d3d9));

	D3D9Hooks::OnDirect3D9Created(d3d9);
	return d3d9;
}

HRESULT WINAPI HookedDirect3DCreate9Ex(UINT sdkVersion, IDirect3D9Ex** out)
{
	const HRESULT result = oDirect3DCreate9Ex(sdkVersion, out);
	LOG("Direct3DCreate9Ex(sdk %u) -> 0x%08lX", sdkVersion, static_cast<unsigned long>(result));

	if (SUCCEEDED(result) && out != nullptr)
		D3D9Hooks::OnDirect3D9Created(*out);

	return result;
}

}

bool D3D9Hooks::Install()
{
	if (D3D9Proxy::IsActive())
	{
		LOG("Loaded as d3d9.dll, so the game calls the mod's own Direct3DCreate9");
		return true;
	}

	if (GetModuleHandleW(L"d3d9.dll") == nullptr)
	{
		LOG("d3d9.dll is not loaded yet, so the overlay cannot attach this run");
		return false;
	}

	const bool plain = HookManager::CreateApiHook(L"d3d9.dll", "Direct3DCreate9", &HookedDirect3DCreate9,
		reinterpret_cast<void**>(&oDirect3DCreate9));
	HookManager::CreateApiHook(L"d3d9.dll", "Direct3DCreate9Ex", &HookedDirect3DCreate9Ex,
		reinterpret_cast<void**>(&oDirect3DCreate9Ex));

	return plain;
}

void D3D9Hooks::OnDirect3D9Created(IDirect3D9* d3d9)
{
	if (d3d9 == nullptr || g_createDeviceHooked)
		return;

	void** const vtable = *reinterpret_cast<void***>(d3d9);

	g_createDeviceHooked = HookManager::CreateAndEnableHook(vtable[kCreateDeviceIndex], &HookedCreateDevice,
		reinterpret_cast<void**>(&oCreateDevice), "IDirect3D9::CreateDevice");
}
