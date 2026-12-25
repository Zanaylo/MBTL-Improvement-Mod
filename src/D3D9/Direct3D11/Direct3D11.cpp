#include "D3D9/Direct3D11/Direct3D11.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/Direct3D11/Direct3D.h"
#include "D3D9/Direct3D11/OwnMethods.h"
#include "D3D9/Direct3D11/ShaderCompiler.h"
#include "D3D9/Direct3D12/RendererChoice.h"

#include <cstdio>

namespace {

using CreateFactory_t = HRESULT(WINAPI*)(REFIID, void**);

constexpr UINT kAmd = 0x1002;

Device11::Gpu g_gpu;
bool g_running = false;
char g_status[256] = "Running on Direct3D 9.";

bool Fail(const char* what, HRESULT result)
{
	sprintf_s(g_status, "%s (0x%08lx), so the game uses Direct3D 9.", what, static_cast<unsigned long>(result));
	LOG("[Direct3D11] %s", g_status);
	return false;
}

HMODULE SystemModule(const char* name)
{
	return LoadLibraryA((GetSystemDirectoryPath() + name).c_str());
}

template <typename Fn>
Fn Import(const char* module, const char* function)
{
	const HMODULE loaded = SystemModule(module);
	return loaded == nullptr ? nullptr : reinterpret_cast<Fn>(GetProcAddress(loaded, function));
}

bool SupportsTearing(IDXGIFactory2* factory)
{
	ComRef<IDXGIFactory5> factory5;
	BOOL supported = FALSE;
	return SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), factory5.OutVoid())) &&
		SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &supported, sizeof(supported))) && supported != FALSE;
}

UINT VendorOf(IDXGIFactory2* factory)
{
	ComRef<IDXGIAdapter1> adapter;
	DXGI_ADAPTER_DESC1 desc = {};
	return SUCCEEDED(factory->EnumAdapters1(0, adapter.Out())) && SUCCEEDED(adapter->GetDesc1(&desc)) ? desc.VendorId : 0;
}

void ProtectAcrossThreads(ID3D11DeviceContext* context)
{
	ComRef<ID3D11Multithread> threads;

	if (SUCCEEDED(context->QueryInterface(__uuidof(ID3D11Multithread), threads.OutVoid())))
		threads->SetMultithreadProtected(TRUE);
}

bool CreateGpu()
{
	const auto createDevice = Import<PFN_D3D11_CREATE_DEVICE>("d3d11.dll", "D3D11CreateDevice");
	const auto createFactory = Import<CreateFactory_t>("dxgi.dll", "CreateDXGIFactory1");

	if (createDevice == nullptr || createFactory == nullptr || !Device11::LoadShaderCompiler())
		return Fail("a Direct3D 11 file of Windows is missing", E_NOINTERFACE);

	const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
	ComRef<ID3D11DeviceContext> context;
	HRESULT result = createDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, ARRAYSIZE(levels),
		D3D11_SDK_VERSION, &g_gpu.device, nullptr, context.Out());

	if (FAILED(result))
		return Fail("the graphics card has no Direct3D 11 device", result);

	result = context->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&g_gpu.context));

	if (FAILED(result))
		return Fail("Direct3D 11.1 is missing", result);

	result = createFactory(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&g_gpu.factory));

	if (FAILED(result))
		return Fail("no DXGI factory", result);

	g_gpu.tearing = SupportsTearing(g_gpu.factory);
	g_gpu.roundsTexels = VendorOf(g_gpu.factory) == kAmd;
	ProtectAcrossThreads(context.Get());
	return true;
}

}

bool Direct3D11::IsChosen()
{
	return RendererChoice::Parse(g_settings.renderer) == RendererChoice::Renderer::Direct3D11;
}

bool Direct3D11::IsRunning()
{
	return g_running;
}

const char* Direct3D11::StatusText()
{
	return g_status;
}

bool Direct3D11::PrepareDevice()
{
	if (!IsChosen())
		return false;

	if (Compat::SafeMode())
	{
		sprintf_s(g_status, "Safe mode is on, so the game uses Direct3D 9.");
		return false;
	}

	static const bool ready = CreateGpu();
	return ready;
}

IDirect3D9* Direct3D11::Wrap(IDirect3D9* windows)
{
	if (windows == nullptr)
		return nullptr;

	g_running = true;
	sprintf_s(g_status, "Running on Direct3D 11.");
	LOG("[Direct3D11] %s (device 0x%p, feature level 0x%x, tearing %d)", g_status, static_cast<void*>(g_gpu.device),
		static_cast<unsigned>(g_gpu.device->GetFeatureLevel()), g_gpu.tearing ? 1 : 0);
	return new Device11::Direct3D(windows, g_gpu);
}

void Direct3D11::OnDeviceRefused(HRESULT result)
{
	g_running = false;
	Fail("the window or the back buffer was refused", result);
}

bool Direct3D11::OwnsMethod(const void* address)
{
	return Device11::OwnMethods::Contains(address);
}
