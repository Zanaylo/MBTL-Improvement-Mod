#pragma once

#include "D3D9/Direct3D11/Counted.h"
#include "D3D9/Direct3D11/Gpu.h"

#include <d3d9.h>

namespace Device11
{
	// Answers about the graphics card and the screen come from Windows' own Direct3D 9.
	class Direct3D final : public Counted<IDirect3D9>
	{
	public:
		Direct3D(IDirect3D9* windows, const Gpu& gpu);
		~Direct3D() override;

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override { return DropReference(); }
		HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void* initialise) override;
		UINT STDMETHODCALLTYPE GetAdapterCount() override;
		HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9* identifier) override;
		UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT adapter, D3DFORMAT format) override;
		HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT adapter, D3DFORMAT format, UINT index, D3DDISPLAYMODE* mode) override;
		HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE* mode) override;
		HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT back, BOOL windowed) override;
		HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, DWORD usage, D3DRESOURCETYPE resource,
			D3DFORMAT format) override;
		HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT adapter, D3DDEVTYPE type, D3DFORMAT format, BOOL windowed,
			D3DMULTISAMPLE_TYPE multisample, DWORD* quality) override;
		HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT target,
			D3DFORMAT depth) override;
		HRESULT STDMETHODCALLTYPE CheckDeviceFormatConversion(UINT adapter, D3DDEVTYPE type, D3DFORMAT source, D3DFORMAT target) override;
		HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS9* caps) override;
		HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT adapter) override;
		HRESULT STDMETHODCALLTYPE CreateDevice(UINT adapter, D3DDEVTYPE type, HWND focus, DWORD behaviour, D3DPRESENT_PARAMETERS* parameters,
			IDirect3DDevice9** device) override;

	private:
		IDirect3D9* m_windows;
		Gpu m_gpu;
	};
}
