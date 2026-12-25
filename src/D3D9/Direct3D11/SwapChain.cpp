#include "D3D9/Direct3D11/SwapChain.h"

#include "Core/logger.h"

namespace {

constexpr UINT kBuffers = 3;
constexpr UINT kFramesAhead = 1;
constexpr DWORD kMostWaitMs = 100;

}

namespace Device11 {

SwapChain::~SwapChain()
{
	if (m_ready != nullptr)
		CloseHandle(m_ready);
}

void SwapChain::DropBuffer()
{
	m_view.Reset();
	m_texture.Reset();
	m_gpu.context->ClearState();
	m_gpu.context->Flush();
}

HRESULT SwapChain::TakeBuffer()
{
	const HRESULT result = m_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), m_texture.OutVoid());
	return FAILED(result) ? result : m_gpu.device->CreateRenderTargetView(m_texture.Get(), nullptr, m_view.Out());
}

HRESULT SwapChain::Create(HWND window, UINT width, UINT height)
{
	DXGI_SWAP_CHAIN_DESC1 desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.BufferCount = kBuffers;
	desc.Scaling = DXGI_SCALING_STRETCH;
	desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
	desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (m_gpu.tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u);

	const HRESULT result = m_gpu.factory->CreateSwapChainForHwnd(m_gpu.device, window, &desc, nullptr, nullptr, m_chain.Out());

	if (FAILED(result))
		return result;

	m_gpu.factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
	ComRef<IDXGISwapChain2> chain2;

	if (SUCCEEDED(m_chain->QueryInterface(__uuidof(IDXGISwapChain2), chain2.OutVoid())))
	{
		chain2->SetMaximumFrameLatency(kFramesAhead);
		m_ready = chain2->GetFrameLatencyWaitableObject();
	}

	m_window = window;
	return S_OK;
}

HRESULT SwapChain::Resize(HWND window, UINT width, UINT height)
{
	DropBuffer();

	if (m_chain && window != m_window)
	{
		m_chain.Reset();
		m_gpu.context->Flush();
		if (m_ready != nullptr)
			CloseHandle(m_ready);

		m_ready = nullptr;
	}

	const UINT flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (m_gpu.tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u);
	const HRESULT result = m_chain ? m_chain->ResizeBuffers(kBuffers, width, height, DXGI_FORMAT_B8G8R8A8_UNORM, flags)
		: Create(window, width, height);

	if (FAILED(result))
	{
		LOG("[Direct3D11] the window refused a %ux%u swap chain (0x%08lx)", width, height, static_cast<unsigned long>(result));
		return result;
	}

	m_width = width;
	m_height = height;
	return TakeBuffer();
}

HRESULT SwapChain::Present(UINT interval)
{
	if (!m_chain)
		return D3DERR_INVALIDCALL;

	const HRESULT result = m_chain->Present(interval, interval == 0 && m_gpu.tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);

	if (result == S_OK && m_ready != nullptr)
		WaitForSingleObject(m_ready, kMostWaitMs);

	if (FAILED(result) && !m_failureLogged)
	{
		m_failureLogged = true;
		LOG("[Direct3D11] a frame could not be shown (0x%08lx, reason 0x%08lx)", static_cast<unsigned long>(result),
			static_cast<unsigned long>(m_gpu.device->GetDeviceRemovedReason()));
	}

	return result;
}

}
