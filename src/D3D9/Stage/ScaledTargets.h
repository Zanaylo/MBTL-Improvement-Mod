#pragma once

#include "D3D9/RenderTargetPool.h"

#include <d3d9.h>

namespace ScaledTargets
{
	void Attach(IDirect3DDevice9* device);

	HRESULT CreateTexture(bool madeByMod, RenderTargetPool::CreateTexture_t original, IDirect3DDevice9* device, UINT width,
		UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** texture,
		HANDLE* shared);
	HRESULT CreateRenderTarget(bool madeByMod, RenderTargetPool::CreateSurface_t original, IDirect3DDevice9* device, UINT width,
		UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD quality, BOOL lockable,
		IDirect3DSurface9** surface, HANDLE* shared);
	HRESULT CreateDepthStencil(bool madeByMod, RenderTargetPool::CreateSurface_t original, IDirect3DDevice9* device, UINT width,
		UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD quality, BOOL discard,
		IDirect3DSurface9** surface, HANDLE* shared);

	void OnDeviceLost();

	bool IsActive();
	bool NeedsRestart();
	bool IsReduced();
	unsigned Width();
	unsigned Height();
	float ScaleX();
	float ScaleY();

	bool IsRegistered(const IDirect3DSurface9* surface);
	bool IsScaled(IDirect3DSurface9* surface);
	bool IsScaledTexture(const IDirect3DBaseTexture9* texture);
	bool BoundIsScaled();

	LONG ToScaledX(LONG value);
	LONG ToScaledY(LONG value);
	LONG ToBaseX(LONG value);
	LONG ToBaseY(LONG value);

	const char* GetStatusText();
}
