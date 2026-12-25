#include "D3D9/Direct3D11/Resources.h"

#include "D3D9/Direct3D11/OwnMethods.h"

namespace {

constexpr size_t kSurfaceMethods = 17;
constexpr size_t kTextureMethods = 22;
constexpr size_t kBufferMethods = 14;

enum Mark : uint32_t
{
	Mark_SurfaceAddRef = 0x100,
	Mark_SurfaceRelease,
	Mark_SurfaceGetDesc,
	Mark_TextureAddRef,
	Mark_TextureRelease,
	Mark_TextureGetLevelDesc,
	Mark_VertexRelease,
	Mark_IndexRelease,
};

bool IsResource(REFIID id)
{
	return id == __uuidof(IUnknown) || id == __uuidof(IDirect3DResource9);
}

UINT LockedSize(UINT offset, UINT size, UINT total)
{
	return size == 0 && offset <= total ? total - offset : size;
}

}

namespace Device11 {

Surface::Surface(IDirect3DDevice9* device, std::shared_ptr<Image> image, UINT level, Texture* container)
	: Resource(device)
	, m_image(std::move(image))
	, m_level(level)
	, m_container(container)
{
	OwnMethods::Register(this, kSurfaceMethods);
}

HRESULT Surface::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DSurface9>(this, IsResource(id) || id == __uuidof(IDirect3DSurface9), out);
}

ULONG Surface::AddRef()
{
	KeepSeparate(Mark_SurfaceAddRef);
	return m_container != nullptr ? m_container->TakeReference() : TakeReference();
}

__declspec(noinline) ULONG Surface::Release()
{
	KeepSeparate(Mark_SurfaceRelease);
	return m_container != nullptr ? m_container->DropReference() : DropReference();
}

void Surface::Hold()
{
	if (m_container != nullptr)
		m_container->Hold();
	else
		Counted::Hold();
}

void Surface::Unhold()
{
	if (m_container != nullptr)
		m_container->Unhold();
	else
		Counted::Unhold();
}

HRESULT Surface::GetContainer(REFIID id, void** container)
{
	if (m_container != nullptr)
		return m_container->QueryInterface(id, container);

	return Owner()->QueryInterface(id, container);
}

__declspec(noinline) HRESULT Surface::GetDesc(D3DSURFACE_DESC* desc)
{
	KeepSeparate(Mark_SurfaceGetDesc);

	if (desc == nullptr)
		return D3DERR_INVALIDCALL;

	*desc = m_image->Describe(m_level);
	return D3D_OK;
}

HRESULT Surface::LockRect(D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
{
	return m_image->Lock(m_level, rect, flags, locked);
}

HRESULT Surface::UnlockRect()
{
	return m_image->Unlock(m_level);
}

HRESULT Surface::GetDC(HDC*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Surface::ReleaseDC(HDC)
{
	return D3DERR_INVALIDCALL;
}

Texture::Texture(IDirect3DDevice9* device, const Gpu& gpu, const ImageShape& shape)
	: Resource(device)
	, m_image(std::make_shared<Image>(gpu, shape))
{
	for (UINT level = 0; level < m_image->Levels(); ++level)
		m_surfaces.push_back(std::make_unique<Surface>(device, m_image, level, this));

	OwnMethods::Register(this, kTextureMethods);
}

HRESULT Texture::QueryInterface(REFIID id, void** out)
{
	const bool known = IsResource(id) || id == __uuidof(IDirect3DBaseTexture9) || id == __uuidof(IDirect3DTexture9);
	return AnswerInterface<IDirect3DTexture9>(this, known, out);
}

ULONG Texture::AddRef()
{
	KeepSeparate(Mark_TextureAddRef);
	return TakeReference();
}

__declspec(noinline) ULONG Texture::Release()
{
	KeepSeparate(Mark_TextureRelease);
	return DropReference();
}

DWORD Texture::SetLOD(DWORD level)
{
	const DWORD previous = m_lod;
	m_lod = level;
	return previous;
}

HRESULT Texture::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE filter)
{
	m_generationFilter = filter;
	return D3D_OK;
}

__declspec(noinline) HRESULT Texture::GetLevelDesc(UINT level, D3DSURFACE_DESC* desc)
{
	KeepSeparate(Mark_TextureGetLevelDesc);

	if (desc == nullptr || level >= m_image->Levels())
		return D3DERR_INVALIDCALL;

	*desc = m_image->Describe(level);
	return D3D_OK;
}

HRESULT Texture::GetSurfaceLevel(UINT level, IDirect3DSurface9** surface)
{
	if (surface == nullptr || level >= m_surfaces.size())
		return D3DERR_INVALIDCALL;

	*surface = m_surfaces[level].get();
	TakeReference();
	return D3D_OK;
}

HRESULT Texture::LockRect(UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
{
	return m_image->Lock(level, rect, flags, locked);
}

HRESULT Texture::UnlockRect(UINT level)
{
	return m_image->Unlock(level);
}

HRESULT Texture::AddDirtyRect(const RECT*)
{
	m_image->MarkAllDirty();
	return D3D_OK;
}

VertexBuffer::VertexBuffer(IDirect3DDevice9* device, const Gpu& gpu, UINT bytes, DWORD usage, DWORD fvf, D3DPOOL pool)
	: Resource(device)
	, m_store(gpu, bytes, usage, D3D11_BIND_VERTEX_BUFFER)
{
	m_desc = { D3DFMT_VERTEXDATA, D3DRTYPE_VERTEXBUFFER, usage, pool, bytes, fvf };
	OwnMethods::Register(this, kBufferMethods);
}

HRESULT VertexBuffer::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DVertexBuffer9>(this, IsResource(id) || id == __uuidof(IDirect3DVertexBuffer9), out);
}

ULONG VertexBuffer::Release()
{
	KeepSeparate(Mark_VertexRelease);
	return DropReference();
}

HRESULT VertexBuffer::Lock(UINT offset, UINT size, void** data, DWORD flags)
{
	return m_store.Lock(offset, LockedSize(offset, size, m_store.Size()), data, flags);
}

HRESULT VertexBuffer::GetDesc(D3DVERTEXBUFFER_DESC* desc)
{
	if (desc == nullptr)
		return D3DERR_INVALIDCALL;

	*desc = m_desc;
	return D3D_OK;
}

IndexBuffer::IndexBuffer(IDirect3DDevice9* device, const Gpu& gpu, UINT bytes, DWORD usage, D3DFORMAT format, D3DPOOL pool)
	: Resource(device)
	, m_store(gpu, bytes, usage, D3D11_BIND_INDEX_BUFFER)
{
	m_desc = { format, D3DRTYPE_INDEXBUFFER, usage, pool, bytes };
	OwnMethods::Register(this, kBufferMethods);
}

HRESULT IndexBuffer::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DIndexBuffer9>(this, IsResource(id) || id == __uuidof(IDirect3DIndexBuffer9), out);
}

ULONG IndexBuffer::Release()
{
	KeepSeparate(Mark_IndexRelease);
	return DropReference();
}

HRESULT IndexBuffer::Lock(UINT offset, UINT size, void** data, DWORD flags)
{
	return m_store.Lock(offset, LockedSize(offset, size, m_store.Size()), data, flags);
}

HRESULT IndexBuffer::GetDesc(D3DINDEXBUFFER_DESC* desc)
{
	if (desc == nullptr)
		return D3DERR_INVALIDCALL;

	*desc = m_desc;
	return D3D_OK;
}

}
