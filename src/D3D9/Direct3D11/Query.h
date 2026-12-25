#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/Counted.h"
#include "D3D9/Direct3D11/Gpu.h"

#include <d3d9.h>

namespace Device11
{
	class Query final : public Counted<IDirect3DQuery9>
	{
	public:
		static bool Supports(D3DQUERYTYPE type);
		Query(IDirect3DDevice9* device, const Gpu& gpu, D3DQUERYTYPE type);

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override { return DropReference(); }
		HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override { return GiveDevice(m_device, device); }
		D3DQUERYTYPE STDMETHODCALLTYPE GetType() override { return m_type; }
		DWORD STDMETHODCALLTYPE GetDataSize() override { return sizeof(DWORD); }
		HRESULT STDMETHODCALLTYPE Issue(DWORD flags) override;
		HRESULT STDMETHODCALLTYPE GetData(void* data, DWORD size, DWORD flags) override;

	private:
		IDirect3DDevice9* m_device;
		Gpu m_gpu;
		D3DQUERYTYPE m_type;
		ComRef<ID3D11Query> m_query;
	};
}
