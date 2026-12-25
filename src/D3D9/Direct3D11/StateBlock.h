#pragma once

#include "D3D9/Direct3D11/Counted.h"
#include "D3D9/Direct3D11/PipelineState.h"

#include <d3d9.h>

namespace Device11
{
	class Device;

	class StateBlock final : public Counted<IDirect3DStateBlock9>
	{
	public:
		explicit StateBlock(Device* device) : m_device(device) {}
		StateBlock(Device* device, const StateMask& mask, const PipelineState& state) : m_device(device), m_mask(mask), m_state(state) {}

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override { return DropReference(); }
		HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override;
		HRESULT STDMETHODCALLTYPE Capture() override;
		HRESULT STDMETHODCALLTYPE Apply() override;

		StateMask& Mask() { return m_mask; }
		PipelineState& State() { return m_state; }

	private:
		Device* m_device;
		StateMask m_mask;
		PipelineState m_state;
	};
}
