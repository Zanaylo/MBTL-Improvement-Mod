#pragma once

#include "D3D9/Direct3D11/BufferStore.h"
#include "D3D9/Direct3D11/Counted.h"
#include "D3D9/Direct3D11/Image.h"
#include "D3D9/Direct3D11/PrivateData.h"

#include <d3d9.h>

#include <memory>
#include <vector>

namespace Device11
{
	template <typename Interface>
	class Resource : public Counted<Interface>
	{
	public:
		explicit Resource(IDirect3DDevice9* device) : m_device(device) {}

		HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override { return GiveDevice(m_device, device); }

		HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID key, const void* data, DWORD size, DWORD flags) override
		{
			return m_private.Set(key, data, size, flags);
		}

		HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID key, void* data, DWORD* size) override
		{
			return m_private.Get(key, data, size);
		}

		HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID key) override { return m_private.Free(key); }

		DWORD STDMETHODCALLTYPE SetPriority(DWORD priority) override
		{
			const DWORD previous = m_priority;
			m_priority = priority;
			return previous;
		}

		DWORD STDMETHODCALLTYPE GetPriority() override { return m_priority; }
		void STDMETHODCALLTYPE PreLoad() override {}

	protected:
		IDirect3DDevice9* Owner() const { return m_device; }

	private:
		IDirect3DDevice9* m_device;
		PrivateData m_private;
		DWORD m_priority = 0;
	};

	class Texture;

	class Surface final : public Resource<IDirect3DSurface9>
	{
	public:
		Surface(IDirect3DDevice9* device, std::shared_ptr<Image> image, UINT level = 0, Texture* container = nullptr);

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override;
		ULONG STDMETHODCALLTYPE Release() override;
		D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_SURFACE; }

		HRESULT STDMETHODCALLTYPE GetContainer(REFIID id, void** container) override;
		HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC* desc) override;
		HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) override;
		HRESULT STDMETHODCALLTYPE UnlockRect() override;
		HRESULT STDMETHODCALLTYPE GetDC(HDC* context) override;
		HRESULT STDMETHODCALLTYPE ReleaseDC(HDC context) override;

		void Hold();
		void Unhold();

		Image& Pixels() const { return *m_image; }
		UINT Level() const { return m_level; }
		UINT Width() const { return m_image->Width(m_level); }
		UINT Height() const { return m_image->Height(m_level); }

	private:
		std::shared_ptr<Image> m_image;
		UINT m_level;
		Texture* m_container;
	};

	class Texture final : public Resource<IDirect3DTexture9>
	{
	public:
		Texture(IDirect3DDevice9* device, const Gpu& gpu, const ImageShape& shape);

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override;
		ULONG STDMETHODCALLTYPE Release() override;
		D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_TEXTURE; }

		DWORD STDMETHODCALLTYPE SetLOD(DWORD level) override;
		DWORD STDMETHODCALLTYPE GetLOD() override { return m_lod; }
		DWORD STDMETHODCALLTYPE GetLevelCount() override { return m_image->Levels(); }
		HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE filter) override;
		D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override { return m_generationFilter; }
		void STDMETHODCALLTYPE GenerateMipSubLevels() override {}

		HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DSURFACE_DESC* desc) override;
		HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT level, IDirect3DSurface9** surface) override;
		HRESULT STDMETHODCALLTYPE LockRect(UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) override;
		HRESULT STDMETHODCALLTYPE UnlockRect(UINT level) override;
		HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT* rect) override;

		Image& Pixels() const { return *m_image; }

	private:
		std::shared_ptr<Image> m_image;
		std::vector<std::unique_ptr<Surface>> m_surfaces;
		D3DTEXTUREFILTERTYPE m_generationFilter = D3DTEXF_LINEAR;
		DWORD m_lod = 0;
	};

	class VertexBuffer final : public Resource<IDirect3DVertexBuffer9>
	{
	public:
		VertexBuffer(IDirect3DDevice9* device, const Gpu& gpu, UINT bytes, DWORD usage, DWORD fvf, D3DPOOL pool);

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return this->TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override;
		D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_VERTEXBUFFER; }
		HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, void** data, DWORD flags) override;
		HRESULT STDMETHODCALLTYPE Unlock() override { m_store.Unlock(); return D3D_OK; }
		HRESULT STDMETHODCALLTYPE GetDesc(D3DVERTEXBUFFER_DESC* desc) override;

		BufferStore& Store() { return m_store; }

	private:
		BufferStore m_store;
		D3DVERTEXBUFFER_DESC m_desc = {};
	};

	class IndexBuffer final : public Resource<IDirect3DIndexBuffer9>
	{
	public:
		IndexBuffer(IDirect3DDevice9* device, const Gpu& gpu, UINT bytes, DWORD usage, D3DFORMAT format, D3DPOOL pool);

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return this->TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override;
		D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_INDEXBUFFER; }
		HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, void** data, DWORD flags) override;
		HRESULT STDMETHODCALLTYPE Unlock() override { m_store.Unlock(); return D3D_OK; }
		HRESULT STDMETHODCALLTYPE GetDesc(D3DINDEXBUFFER_DESC* desc) override;

		BufferStore& Store() { return m_store; }
		D3DFORMAT IndexFormat() const { return m_desc.Format; }

	private:
		BufferStore m_store;
		D3DINDEXBUFFER_DESC m_desc = {};
	};
}
