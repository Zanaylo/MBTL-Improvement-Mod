#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/Gpu.h"

#include <Windows.h>
#include <d3d9.h>

namespace Device11
{
	class SwapChain
	{
	public:
		explicit SwapChain(const Gpu& gpu) : m_gpu(gpu) {}
		~SwapChain();
		SwapChain(const SwapChain&) = delete;
		SwapChain& operator=(const SwapChain&) = delete;

		HRESULT Resize(HWND window, UINT width, UINT height);
		HRESULT Present(UINT interval);

		ID3D11Texture2D* Texture() const { return m_texture.Get(); }
		ID3D11RenderTargetView* View() const { return m_view.Get(); }
		UINT Width() const { return m_width; }
		UINT Height() const { return m_height; }

	private:
		HRESULT Create(HWND window, UINT width, UINT height);
		HRESULT TakeBuffer();
		void DropBuffer();

		Gpu m_gpu;
		ComRef<IDXGISwapChain1> m_chain;
		ComRef<ID3D11Texture2D> m_texture;
		ComRef<ID3D11RenderTargetView> m_view;
		HWND m_window = nullptr;
		HANDLE m_ready = nullptr;
		UINT m_width = 0;
		UINT m_height = 0;
		bool m_failureLogged = false;
	};
}
