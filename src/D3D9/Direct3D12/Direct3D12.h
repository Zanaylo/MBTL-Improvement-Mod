#pragma once

#include <Windows.h>
#include <d3d9.h>

struct ID3D12CommandQueue;
struct ID3D12Device;

namespace Direct3D12
{
	bool IsChosen();
	void Choose(bool on);

	IDirect3D9* CreateDirect3D9(UINT sdkVersion);
	bool IsRunning();
	const char* StatusText();

	ID3D12Device* Device();
	ID3D12CommandQueue* Queue();
	HMODULE LoadSystemModule(const char* name);
	void LogDebugMessages();
}
