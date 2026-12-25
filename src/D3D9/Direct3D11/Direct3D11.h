#pragma once

#include <Windows.h>
#include <d3d9.h>

namespace Direct3D11
{
	bool IsChosen();
	bool IsRunning();
	const char* StatusText();

	template <typename Create>
	IDirect3D9* CreateDirect3D9(UINT sdkVersion, Create windows);

	bool PrepareDevice();
	IDirect3D9* Wrap(IDirect3D9* windows);
	void OnDeviceRefused(HRESULT result);
	bool OwnsMethod(const void* address);
}

template <typename Create>
IDirect3D9* Direct3D11::CreateDirect3D9(UINT sdkVersion, Create windows)
{
	return PrepareDevice() ? Wrap(windows(sdkVersion)) : nullptr;
}
