#include "D3D9/Direct3D11/Device.h"

#include "Core/logger.h"
#include "D3D9/Direct3D11/Notices.h"
#include "D3D9/Direct3D11/OwnMethods.h"
#include "D3D9/Direct3D11/Query.h"
#include "D3D9/Direct3D12/PresentRules.h"

#include <algorithm>
#include <cstring>

namespace {

using namespace Device11;

constexpr size_t kDeviceMethods = 119;
constexpr DWORD kFirstVertexSampler = D3DVERTEXTEXTURESAMPLER0;
constexpr UINT kFreeTextureMemory = 1024u * 1024u * 1024u;

enum Mark : uint32_t
{
	Mark_Reset = 0x200,
	Mark_Present,
	Mark_CreateTexture,
	Mark_CreateRenderTarget,
	Mark_CreateDepth,
	Mark_UpdateSurface,
	Mark_GetTargetData,
	Mark_Stretch,
	Mark_Fill,
	Mark_SetTarget,
	Mark_Clear,
	Mark_SetViewport,
	Mark_GetViewport,
	Mark_SetTexture,
	Mark_SetScissor,
	Mark_GetScissor,
	Mark_Draw,
	Mark_DrawIndexed,
	Mark_DrawMemory,
	Mark_DrawIndexedMemory,
	Mark_SetDeclaration,
	Mark_SetFvf,
};

template <typename Mine, typename Interface>
Mine* As(Interface* object)
{
	return static_cast<Mine*>(object);
}

template <typename Mine, typename Interface>
HRESULT Give(const Bound<Mine>& bound, Interface** out)
{
	if (out == nullptr)
		return D3DERR_INVALIDCALL;

	*out = bound.Get();

	if (bound)
		bound->AddRef();

	return D3D_OK;
}

template <typename Mine, typename Interface>
HRESULT GiveNew(Mine* created, Interface** out)
{
	*out = created;
	return D3D_OK;
}

template <typename Value>
HRESULT Read(const Value* source, Value* target, UINT start, UINT count, UINT limit)
{
	if (target == nullptr || start + count > limit)
		return D3DERR_INVALIDCALL;

	std::memcpy(target, source, sizeof(Value) * count);
	return D3D_OK;
}

uint32_t DirtyOf(D3DRENDERSTATETYPE state)
{
	switch (state)
	{
	case D3DRS_ALPHABLENDENABLE:
	case D3DRS_SEPARATEALPHABLENDENABLE:
	case D3DRS_SRCBLEND:
	case D3DRS_DESTBLEND:
	case D3DRS_BLENDOP:
	case D3DRS_SRCBLENDALPHA:
	case D3DRS_DESTBLENDALPHA:
	case D3DRS_BLENDOPALPHA:
	case D3DRS_BLENDFACTOR:
	case D3DRS_COLORWRITEENABLE:
	case D3DRS_COLORWRITEENABLE1:
	case D3DRS_COLORWRITEENABLE2:
	case D3DRS_COLORWRITEENABLE3:
		return Dirty_Blend;
	case D3DRS_ZENABLE:
	case D3DRS_ZWRITEENABLE:
	case D3DRS_ZFUNC:
	case D3DRS_STENCILENABLE:
	case D3DRS_STENCILFAIL:
	case D3DRS_STENCILZFAIL:
	case D3DRS_STENCILPASS:
	case D3DRS_STENCILFUNC:
	case D3DRS_STENCILREF:
	case D3DRS_STENCILMASK:
	case D3DRS_STENCILWRITEMASK:
	case D3DRS_TWOSIDEDSTENCILMODE:
	case D3DRS_CCW_STENCILFAIL:
	case D3DRS_CCW_STENCILZFAIL:
	case D3DRS_CCW_STENCILPASS:
	case D3DRS_CCW_STENCILFUNC:
		return Dirty_Depth;
	case D3DRS_FILLMODE:
	case D3DRS_CULLMODE:
	case D3DRS_DEPTHBIAS:
	case D3DRS_SLOPESCALEDEPTHBIAS:
	case D3DRS_CLIPPING:
	case D3DRS_MULTISAMPLEANTIALIAS:
		return Dirty_Rasterizer;
	case D3DRS_SCISSORTESTENABLE:
		return Dirty_Place;
	case D3DRS_ALPHATESTENABLE:
	case D3DRS_ALPHAFUNC:
	case D3DRS_ALPHAREF:
	case D3DRS_TEXTUREFACTOR:
		return Dirty_Rules;
	case D3DRS_SPECULARENABLE:
	case D3DRS_FOGENABLE:
	case D3DRS_CLIPPLANEENABLE:
	case D3DRS_SHADEMODE:
	case D3DRS_SRGBWRITEENABLE:
	case D3DRS_LIGHTING:
		return Dirty_Programs;
	default:
		return 0;
	}
}

D3DMATRIX Multiplied(const D3DMATRIX& a, const D3DMATRIX& b)
{
	D3DMATRIX product = {};

	for (int row = 0; row < 4; ++row)
	{
		for (int column = 0; column < 4; ++column)
		{
			for (int step = 0; step < 4; ++step)
				product.m[row][column] += a.m[row][step] * b.m[step][column];
		}
	}

	return product;
}

bool IsTextureFormat(D3DFORMAT format, DWORD usage)
{
	const FormatInfo* const info = FindFormat(format);

	if (info == nullptr || info->isDepth)
		return false;

	return (usage & D3DUSAGE_RENDERTARGET) == 0 || (info->blockSize == 1 && info->expansion == Expansion::None);
}

}

namespace Device11 {

HRESULT ScreenChain::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DSwapChain9>(this, id == __uuidof(IUnknown) || id == __uuidof(IDirect3DSwapChain9), out);
}

ULONG ScreenChain::AddRef()
{
	return m_device.AddRef();
}

ULONG ScreenChain::Release()
{
	return m_device.Release();
}

HRESULT ScreenChain::Present(const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty, DWORD)
{
	return static_cast<IDirect3DDevice9&>(m_device).Present(source, target, window, dirty);
}

HRESULT ScreenChain::GetFrontBufferData(IDirect3DSurface9* target)
{
	return m_device.GetFrontBufferData(0, target);
}

HRESULT ScreenChain::GetBackBuffer(UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface)
{
	return m_device.GetBackBuffer(0, index, type, surface);
}

HRESULT ScreenChain::GetRasterStatus(D3DRASTER_STATUS* status)
{
	return m_device.GetRasterStatus(0, status);
}

HRESULT ScreenChain::GetDisplayMode(D3DDISPLAYMODE* mode)
{
	return m_device.GetDisplayMode(0, mode);
}

HRESULT ScreenChain::GetDevice(IDirect3DDevice9** device)
{
	return GiveDevice(static_cast<IDirect3DDevice9*>(&m_device), device);
}

HRESULT ScreenChain::GetPresentParameters(D3DPRESENT_PARAMETERS* parameters)
{
	if (parameters == nullptr)
		return D3DERR_INVALIDCALL;

	*parameters = m_device.Parameters();
	return D3D_OK;
}

Device::Device(const Gpu& gpu, IDirect3D9* direct3D, const D3DDEVICE_CREATION_PARAMETERS& creation)
	: m_gpu(gpu)
	, m_direct3D(direct3D)
	, m_creation(creation)
	, m_screen(*this)
	, m_renderer(gpu)
{
	m_direct3D->AddRef();
	OwnMethods::Register(this, kDeviceMethods);

	for (UINT level = 0; level < 256; ++level)
		m_gamma.red[level] = m_gamma.green[level] = m_gamma.blue[level] = static_cast<WORD>(level * 257);
}

Device::~Device()
{
	ClearBindings();

	for (Declaration* const declaration : m_fvfDeclarations)
		declaration->Release();

	if (m_recording != nullptr)
		m_recording->Release();

	m_gpu.context->ClearState();
	m_direct3D->Release();
}

HRESULT Device::Start(D3DPRESENT_PARAMETERS& parameters)
{
	m_swapChain = std::make_unique<SwapChain>(m_gpu);

	if (!m_renderer.Create())
	{
		LOG("[Direct3D11] the renderer's own shaders or buffers could not be created");
		return D3DERR_NOTAVAILABLE;
	}

	return MakeScreen(parameters);
}

void Device::ClearBindings()
{
	m_state = PipelineState();

	for (UINT index = 0; index < kTargets; ++index)
		m_renderer.SetTarget(index, nullptr);

	m_renderer.SetDepth(nullptr);
	m_backBuffer.Set(nullptr);
	m_autoDepth.Set(nullptr);
}

HRESULT Device::MakeScreen(D3DPRESENT_PARAMETERS& parameters)
{
	const HWND window = parameters.hDeviceWindow != nullptr ? parameters.hDeviceWindow : m_creation.hFocusWindow;
	RECT client = {};
	GetClientRect(window, &client);

	if (parameters.BackBufferWidth == 0)
		parameters.BackBufferWidth = (std::max)(client.right, 1l);

	if (parameters.BackBufferHeight == 0)
		parameters.BackBufferHeight = (std::max)(client.bottom, 1l);

	if (parameters.BackBufferFormat == D3DFMT_UNKNOWN)
		parameters.BackBufferFormat = D3DFMT_X8R8G8B8;

	if (parameters.BackBufferCount == 0)
		parameters.BackBufferCount = 1;

	if (!IsTextureFormat(parameters.BackBufferFormat, D3DUSAGE_RENDERTARGET))
		return D3DERR_NOTAVAILABLE;

	const HRESULT result = m_swapChain->Resize(window, parameters.BackBufferWidth, parameters.BackBufferHeight);

	if (FAILED(result))
		return D3DERR_NOTAVAILABLE;

	const ImageShape shape = { parameters.BackBufferWidth, parameters.BackBufferHeight, 1, D3DUSAGE_RENDERTARGET, parameters.BackBufferFormat,
		D3DPOOL_DEFAULT, parameters.MultiSampleType, parameters.MultiSampleQuality };
	Surface* const backBuffer = new Surface(this, std::make_shared<Image>(m_gpu, shape));
	m_backBuffer.Set(backBuffer);
	backBuffer->Release();
	m_renderer.SetTarget(0, backBuffer);
	PlaceWholeTarget(*backBuffer);

	if (parameters.EnableAutoDepthStencil)
	{
		ImageShape depthShape = shape;
		depthShape.usage = D3DUSAGE_DEPTHSTENCIL;
		depthShape.format = parameters.AutoDepthStencilFormat;
		const FormatInfo* const format = FindFormat(depthShape.format);

		if (format == nullptr || !format->isDepth)
			return D3DERR_NOTAVAILABLE;

		Surface* const depth = new Surface(this, std::make_shared<Image>(m_gpu, depthShape));
		m_autoDepth.Set(depth);
		depth->Release();
		m_renderer.SetDepth(depth);
	}

	m_state.render[D3DRS_ZENABLE] = parameters.EnableAutoDepthStencil ? D3DZB_TRUE : D3DZB_FALSE;
	m_parameters = parameters;
	m_renderer.Forget();
	return D3D_OK;
}

HRESULT Device::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DDevice9>(this, id == __uuidof(IUnknown) || id == __uuidof(IDirect3DDevice9), out);
}

HRESULT Device::TestCooperativeLevel()
{
	return m_lost ? D3DERR_DEVICELOST : D3D_OK;
}

UINT Device::GetAvailableTextureMem()
{
	return kFreeTextureMemory;
}

HRESULT Device::GetDirect3D(IDirect3D9** direct3D)
{
	if (direct3D == nullptr)
		return D3DERR_INVALIDCALL;

	m_direct3D->AddRef();
	*direct3D = m_direct3D;
	return D3D_OK;
}

HRESULT Device::GetDeviceCaps(D3DCAPS9* caps)
{
	return m_direct3D->GetDeviceCaps(m_creation.AdapterOrdinal, m_creation.DeviceType, caps);
}

HRESULT Device::GetDisplayMode(UINT, D3DDISPLAYMODE* mode)
{
	return m_direct3D->GetAdapterDisplayMode(m_creation.AdapterOrdinal, mode);
}

HRESULT Device::GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* parameters)
{
	if (parameters == nullptr)
		return D3DERR_INVALIDCALL;

	*parameters = m_creation;
	return D3D_OK;
}

HRESULT Device::SetCursorProperties(UINT, UINT, IDirect3DSurface9*)
{
	ReportOnce("a cursor drawn by the device");
	return D3D_OK;
}

void Device::SetCursorPosition(int x, int y, DWORD)
{
	SetCursorPos(x, y);
}

BOOL Device::ShowCursor(BOOL show)
{
	const BOOL previous = m_cursorShown;
	m_cursorShown = show;
	return previous;
}

HRESULT Device::CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS*, IDirect3DSwapChain9**)
{
	return D3DERR_NOTAVAILABLE;
}

HRESULT Device::GetSwapChain(UINT index, IDirect3DSwapChain9** chain)
{
	if (index != 0 || chain == nullptr)
		return D3DERR_INVALIDCALL;

	AddRef();
	*chain = &m_screen;
	return D3D_OK;
}

__declspec(noinline) HRESULT Device::Reset(D3DPRESENT_PARAMETERS* parameters)
{
	KeepSeparate(Mark_Reset);

	if (parameters == nullptr)
		return D3DERR_INVALIDCALL;

	ClearBindings();
	return MakeScreen(*parameters);
}

__declspec(noinline) HRESULT Device::Present(const RECT*, const RECT*, HWND, const RGNDATA*)
{
	KeepSeparate(Mark_Present);

	if (!m_renderer.ShowOn(m_backBuffer->Pixels(), m_swapChain->Texture(), m_swapChain->View(), m_swapChain->Width(), m_swapChain->Height()))
		return D3DERR_INVALIDCALL;

	const HRESULT result = m_swapChain->Present(PresentRules::SyncInterval(m_parameters.PresentationInterval));

	if (result != DXGI_ERROR_DEVICE_REMOVED && result != DXGI_ERROR_DEVICE_RESET)
		return D3D_OK;

	m_lost = true;
	return D3DERR_DEVICELOST;
}

HRESULT Device::GetBackBuffer(UINT chain, UINT index, D3DBACKBUFFER_TYPE, IDirect3DSurface9** surface)
{
	return chain != 0 || index != 0 ? D3DERR_INVALIDCALL : Give(m_backBuffer, surface);
}

HRESULT Device::GetRasterStatus(UINT, D3DRASTER_STATUS*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::SetDialogBoxMode(BOOL)
{
	return D3D_OK;
}

void Device::SetGammaRamp(UINT, DWORD, const D3DGAMMARAMP* ramp)
{
	if (ramp == nullptr)
		return;

	if (std::memcmp(&m_gamma, ramp, sizeof(m_gamma)) != 0)
		ReportOnce("a gamma ramp");

	m_gamma = *ramp;
}

void Device::GetGammaRamp(UINT, D3DGAMMARAMP* ramp)
{
	if (ramp != nullptr)
		*ramp = m_gamma;
}

__declspec(noinline) HRESULT Device::CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
	IDirect3DTexture9** texture, HANDLE*)
{
	KeepSeparate(Mark_CreateTexture);

	if (texture == nullptr || width == 0 || height == 0 || !IsTextureFormat(format, usage) || (usage & D3DUSAGE_DEPTHSTENCIL) != 0)
		return D3DERR_INVALIDCALL;

	const ImageShape shape = { width, height, levels, usage, format, pool, D3DMULTISAMPLE_NONE, 0 };
	return GiveNew(new Texture(this, m_gpu, shape), texture);
}

HRESULT Device::CreateVolumeTexture(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture9**, HANDLE*)
{
	ReportOnce("volume textures");
	return D3DERR_NOTAVAILABLE;
}

HRESULT Device::CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture9**, HANDLE*)
{
	ReportOnce("cube textures");
	return D3DERR_NOTAVAILABLE;
}

HRESULT Device::CreateVertexBuffer(UINT bytes, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** buffer, HANDLE*)
{
	return bytes == 0 || buffer == nullptr ? D3DERR_INVALIDCALL : GiveNew(new VertexBuffer(this, m_gpu, bytes, usage, fvf, pool), buffer);
}

HRESULT Device::CreateIndexBuffer(UINT bytes, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9** buffer, HANDLE*)
{
	return bytes == 0 || buffer == nullptr ? D3DERR_INVALIDCALL : GiveNew(new IndexBuffer(this, m_gpu, bytes, usage, format, pool), buffer);
}

HRESULT Device::CreateSurface(const ImageShape& shape, IDirect3DSurface9** surface)
{
	if (surface == nullptr || shape.width == 0 || shape.height == 0)
		return D3DERR_INVALIDCALL;

	return GiveNew(new Surface(this, std::make_shared<Image>(m_gpu, shape)), surface);
}

__declspec(noinline) HRESULT Device::CreateRenderTarget(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample,
	DWORD quality, BOOL, IDirect3DSurface9** surface, HANDLE*)
{
	KeepSeparate(Mark_CreateRenderTarget);

	if (!IsTextureFormat(format, D3DUSAGE_RENDERTARGET))
		return D3DERR_INVALIDCALL;

	return CreateSurface({ width, height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, multisample, quality }, surface);
}

__declspec(noinline) HRESULT Device::CreateDepthStencilSurface(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample,
	DWORD quality, BOOL, IDirect3DSurface9** surface, HANDLE*)
{
	KeepSeparate(Mark_CreateDepth);
	const FormatInfo* const info = FindFormat(format);

	if (info == nullptr || !info->isDepth)
		return D3DERR_INVALIDCALL;

	return CreateSurface({ width, height, 1, D3DUSAGE_DEPTHSTENCIL, format, D3DPOOL_DEFAULT, multisample, quality }, surface);
}

__declspec(noinline) HRESULT Device::UpdateSurface(IDirect3DSurface9* source, const RECT* area, IDirect3DSurface9* target, const POINT* at)
{
	KeepSeparate(Mark_UpdateSurface);

	if (source == nullptr || target == nullptr)
		return D3DERR_INVALIDCALL;

	Surface& from = *As<Surface>(source);
	Surface& to = *As<Surface>(target);
	const RECT whole = { 0, 0, static_cast<LONG>(from.Width()), static_cast<LONG>(from.Height()) };
	return to.Pixels().Update(to.Level(), at != nullptr ? *at : POINT{ 0, 0 }, from.Pixels(), from.Level(), area != nullptr ? *area : whole);
}

HRESULT Device::UpdateTexture(IDirect3DBaseTexture9* source, IDirect3DBaseTexture9* target)
{
	if (source == nullptr || target == nullptr)
		return D3DERR_INVALIDCALL;

	return As<Texture>(target)->Pixels().UpdateFrom(As<Texture>(source)->Pixels());
}

__declspec(noinline) HRESULT Device::GetRenderTargetData(IDirect3DSurface9* source, IDirect3DSurface9* target)
{
	KeepSeparate(Mark_GetTargetData);

	if (source == nullptr || target == nullptr)
		return D3DERR_INVALIDCALL;

	Surface& from = *As<Surface>(source);
	Surface& to = *As<Surface>(target);
	return from.Pixels().ReadBack(from.Level(), to.Pixels(), to.Level());
}

HRESULT Device::GetFrontBufferData(UINT, IDirect3DSurface9* target)
{
	if (target == nullptr)
		return D3DERR_INVALIDCALL;

	const ImageShape& screen = m_backBuffer->Pixels().Shape();
	const ImageShape shape = { screen.width, screen.height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, D3DMULTISAMPLE_NONE, 0 };
	IDirect3DSurface9* plain = nullptr;
	CreateSurface(shape, &plain);
	Surface& readable = *As<Surface>(plain);
	HRESULT result = m_renderer.Stretch(*m_backBuffer.Get(), nullptr, readable, nullptr, D3DTEXF_NONE);

	if (SUCCEEDED(result))
		result = readable.Pixels().ReadBack(0, As<Surface>(target)->Pixels(), As<Surface>(target)->Level());

	plain->Release();
	return result;
}

__declspec(noinline) HRESULT Device::StretchRect(IDirect3DSurface9* source, const RECT* from, IDirect3DSurface9* target, const RECT* to,
	D3DTEXTUREFILTERTYPE filter)
{
	KeepSeparate(Mark_Stretch);

	if (source == nullptr || target == nullptr)
		return D3DERR_INVALIDCALL;

	return m_renderer.Stretch(*As<Surface>(source), from, *As<Surface>(target), to, filter);
}

__declspec(noinline) HRESULT Device::ColorFill(IDirect3DSurface9* surface, const RECT* area, D3DCOLOR colour)
{
	KeepSeparate(Mark_Fill);
	return surface == nullptr ? D3DERR_INVALIDCALL : m_renderer.Fill(*As<Surface>(surface), area, colour);
}

HRESULT Device::CreateOffscreenPlainSurface(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9** surface, HANDLE*)
{
	if (!IsTextureFormat(format, 0))
		return D3DERR_INVALIDCALL;

	return CreateSurface({ width, height, 1, 0, format, pool, D3DMULTISAMPLE_NONE, 0 }, surface);
}

void Device::PlaceWholeTarget(const Surface& surface)
{
	m_state.viewport = { 0, 0, surface.Width(), surface.Height(), 0.0f, 1.0f };
	m_state.scissor = { 0, 0, static_cast<LONG>(surface.Width()), static_cast<LONG>(surface.Height()) };
	m_renderer.MarkDirty(Dirty_Place);
}

__declspec(noinline) HRESULT Device::SetRenderTarget(DWORD index, IDirect3DSurface9* surface)
{
	KeepSeparate(Mark_SetTarget);

	if (index >= kTargets || (index == 0 && surface == nullptr))
		return D3DERR_INVALIDCALL;

	Surface* const target = As<Surface>(surface);

	if (target != nullptr && (target->Pixels().Shape().usage & D3DUSAGE_RENDERTARGET) == 0)
		return D3DERR_INVALIDCALL;

	m_renderer.SetTarget(index, target);

	if (index == 0)
		PlaceWholeTarget(*target);

	return D3D_OK;
}

HRESULT Device::GetRenderTarget(DWORD index, IDirect3DSurface9** surface)
{
	if (index >= kTargets || surface == nullptr)
		return D3DERR_INVALIDCALL;

	Surface* const target = m_renderer.Target(index);
	*surface = target;

	if (target == nullptr)
		return D3DERR_NOTFOUND;

	target->AddRef();
	return D3D_OK;
}

HRESULT Device::SetDepthStencilSurface(IDirect3DSurface9* surface)
{
	Surface* const depth = As<Surface>(surface);

	if (depth != nullptr && !depth->Pixels().Format().isDepth)
		return D3DERR_INVALIDCALL;

	m_renderer.SetDepth(depth);
	return D3D_OK;
}

HRESULT Device::GetDepthStencilSurface(IDirect3DSurface9** surface)
{
	if (surface == nullptr)
		return D3DERR_INVALIDCALL;

	Surface* const depth = m_renderer.Depth();
	*surface = depth;

	if (depth == nullptr)
		return D3DERR_NOTFOUND;

	depth->AddRef();
	return D3D_OK;
}

HRESULT Device::BeginScene()
{
	return D3D_OK;
}

HRESULT Device::EndScene()
{
	return D3D_OK;
}

__declspec(noinline) HRESULT Device::Clear(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR colour, float depth, DWORD stencil)
{
	KeepSeparate(Mark_Clear);
	return m_renderer.Clear(m_state, count, rects, flags, colour, depth, stencil);
}

void Device::Note(uint32_t dirty)
{
	if (!IsRecording())
		m_renderer.MarkDirty(dirty);
}

void Device::Note(Single single, uint32_t dirty)
{
	if (IsRecording())
		m_recording->Mask().Mark(single);
	else
		m_renderer.MarkDirty(dirty);
}

HRESULT Device::SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix)
{
	const int index = TransformIndex(state);

	if (matrix == nullptr)
		return D3DERR_INVALIDCALL;

	if (index < 0)
		return D3D_OK;

	Written().transforms[index] = *matrix;

	if (IsRecording())
		m_recording->Mask().transforms.Set(index);

	Note(Dirty_Place);
	return D3D_OK;
}

HRESULT Device::GetTransform(D3DTRANSFORMSTATETYPE state, D3DMATRIX* matrix)
{
	const int index = TransformIndex(state);

	if (index < 0 || matrix == nullptr)
		return D3DERR_INVALIDCALL;

	*matrix = m_state.transforms[index];
	return D3D_OK;
}

HRESULT Device::MultiplyTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix)
{
	const int index = TransformIndex(state);

	if (index < 0 || matrix == nullptr)
		return D3DERR_INVALIDCALL;

	const D3DMATRIX product = Multiplied(*matrix, m_state.transforms[index]);
	return SetTransform(state, &product);
}

__declspec(noinline) HRESULT Device::SetViewport(const D3DVIEWPORT9* viewport)
{
	KeepSeparate(Mark_SetViewport);

	if (viewport == nullptr)
		return D3DERR_INVALIDCALL;

	Written().viewport = *viewport;
	Note(Single::Viewport, Dirty_Place);
	return D3D_OK;
}

__declspec(noinline) HRESULT Device::GetViewport(D3DVIEWPORT9* viewport)
{
	KeepSeparate(Mark_GetViewport);

	if (viewport == nullptr)
		return D3DERR_INVALIDCALL;

	*viewport = m_state.viewport;
	return D3D_OK;
}

HRESULT Device::SetMaterial(const D3DMATERIAL9* material)
{
	if (material == nullptr)
		return D3DERR_INVALIDCALL;

	Written().material = *material;
	Note(Single::Material, 0);
	return D3D_OK;
}

HRESULT Device::GetMaterial(D3DMATERIAL9* material)
{
	if (material == nullptr)
		return D3DERR_INVALIDCALL;

	*material = m_state.material;
	return D3D_OK;
}

HRESULT Device::SetLight(DWORD, const D3DLIGHT9*)
{
	return D3D_OK;
}

HRESULT Device::GetLight(DWORD, D3DLIGHT9*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::LightEnable(DWORD, BOOL)
{
	return D3D_OK;
}

HRESULT Device::GetLightEnable(DWORD, BOOL* enable)
{
	if (enable == nullptr)
		return D3DERR_INVALIDCALL;

	*enable = FALSE;
	return D3D_OK;
}

HRESULT Device::SetClipPlane(DWORD, const float*)
{
	return D3D_OK;
}

HRESULT Device::GetClipPlane(DWORD, float*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::SetRenderState(D3DRENDERSTATETYPE state, DWORD value)
{
	if (static_cast<UINT>(state) >= kRenderStates)
		return D3DERR_INVALIDCALL;

	if (IsRecording())
	{
		m_recording->State().render[state] = value;
		m_recording->Mask().render.Set(state);
		return D3D_OK;
	}

	if (m_state.render[state] == value)
		return D3D_OK;

	m_state.render[state] = value;
	m_renderer.MarkDirty(DirtyOf(state));
	return D3D_OK;
}

HRESULT Device::GetRenderState(D3DRENDERSTATETYPE state, DWORD* value)
{
	if (static_cast<UINT>(state) >= kRenderStates || value == nullptr)
		return D3DERR_INVALIDCALL;

	*value = m_state.render[state];
	return D3D_OK;
}

HRESULT Device::CreateStateBlock(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9** block)
{
	if (block == nullptr)
		return D3DERR_INVALIDCALL;

	return GiveNew(new StateBlock(this, StateMask::Of(type), m_state), block);
}

HRESULT Device::BeginStateBlock()
{
	if (IsRecording())
		return D3DERR_INVALIDCALL;

	m_recording = new StateBlock(this);
	return D3D_OK;
}

HRESULT Device::EndStateBlock(IDirect3DStateBlock9** block)
{
	if (!IsRecording() || block == nullptr)
		return D3DERR_INVALIDCALL;

	*block = m_recording;
	m_recording = nullptr;
	return D3D_OK;
}

HRESULT Device::SetClipStatus(const D3DCLIPSTATUS9* status)
{
	if (status == nullptr)
		return D3DERR_INVALIDCALL;

	m_clipStatus = *status;
	return D3D_OK;
}

HRESULT Device::GetClipStatus(D3DCLIPSTATUS9* status)
{
	if (status == nullptr)
		return D3DERR_INVALIDCALL;

	*status = m_clipStatus;
	return D3D_OK;
}

HRESULT Device::GetTexture(DWORD stage, IDirect3DBaseTexture9** texture)
{
	if (texture == nullptr)
		return D3DERR_INVALIDCALL;

	*texture = nullptr;
	return stage >= kSamplers ? D3D_OK : Give(m_state.textures[stage], texture);
}

__declspec(noinline) HRESULT Device::SetTexture(DWORD stage, IDirect3DBaseTexture9* texture)
{
	KeepSeparate(Mark_SetTexture);

	if (stage >= kFirstVertexSampler)
		return D3D_OK;

	if (stage >= kSamplers)
		return D3DERR_INVALIDCALL;

	Bound<Texture>& bound = Written().textures[stage];
	const bool had = static_cast<bool>(bound);
	bound.Set(As<Texture>(texture));

	if (IsRecording())
		m_recording->Mask().textures.Set(stage);
	else if (had != (texture != nullptr) && !m_state.pixelShader)
		m_renderer.MarkDirty(Dirty_Programs);

	return D3D_OK;
}

HRESULT Device::GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD* value)
{
	if (stage >= kStages || static_cast<UINT>(type) >= kStageStates || value == nullptr)
		return D3DERR_INVALIDCALL;

	*value = m_state.stages[stage][type];
	return D3D_OK;
}

HRESULT Device::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
{
	if (stage >= kStages || static_cast<UINT>(type) >= kStageStates)
		return D3DERR_INVALIDCALL;

	DWORD& written = Written().stages[stage][type];

	if (IsRecording())
		m_recording->Mask().stages.Set(stage * kStageStates + type);
	else if (written != value)
		m_renderer.MarkDirty(Dirty_Programs);

	written = value;
	return D3D_OK;
}

HRESULT Device::GetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD* value)
{
	if (sampler >= kSamplers || static_cast<UINT>(type) >= kSamplerStates || value == nullptr)
		return D3DERR_INVALIDCALL;

	*value = m_state.samplers[sampler][type];
	return D3D_OK;
}

HRESULT Device::SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value)
{
	if (sampler >= kFirstVertexSampler)
		return D3D_OK;

	if (sampler >= kSamplers || static_cast<UINT>(type) >= kSamplerStates)
		return D3DERR_INVALIDCALL;

	if (type == D3DSAMP_SRGBTEXTURE && value != 0)
		ReportOnce("sRGB textures");

	DWORD& written = Written().samplers[sampler][type];

	if (IsRecording())
		m_recording->Mask().samplers.Set(sampler * kSamplerStates + type);
	else if (written != value)
		m_renderer.MarkDirty(Dirty_Samplers);

	written = value;
	return D3D_OK;
}

HRESULT Device::ValidateDevice(DWORD* passes)
{
	if (passes != nullptr)
		*passes = 1;

	return D3D_OK;
}

HRESULT Device::SetPaletteEntries(UINT, const PALETTEENTRY*)
{
	return D3D_OK;
}

HRESULT Device::GetPaletteEntries(UINT, PALETTEENTRY*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::SetCurrentTexturePalette(UINT)
{
	return D3D_OK;
}

HRESULT Device::GetCurrentTexturePalette(UINT*)
{
	return D3DERR_INVALIDCALL;
}

__declspec(noinline) HRESULT Device::SetScissorRect(const RECT* rect)
{
	KeepSeparate(Mark_SetScissor);

	if (rect == nullptr)
		return D3DERR_INVALIDCALL;

	Written().scissor = *rect;
	Note(Single::Scissor, Dirty_Place);
	return D3D_OK;
}

__declspec(noinline) HRESULT Device::GetScissorRect(RECT* rect)
{
	KeepSeparate(Mark_GetScissor);

	if (rect == nullptr)
		return D3DERR_INVALIDCALL;

	*rect = m_state.scissor;
	return D3D_OK;
}

HRESULT Device::SetSoftwareVertexProcessing(BOOL)
{
	return D3D_OK;
}

HRESULT Device::SetNPatchMode(float)
{
	return D3D_OK;
}

__declspec(noinline) HRESULT Device::DrawPrimitive(D3DPRIMITIVETYPE type, UINT start, UINT count)
{
	KeepSeparate(Mark_Draw);
	const UINT vertices = type == D3DPT_TRIANGLELIST ? count * 3 : type == D3DPT_LINELIST ? count * 2 : type == D3DPT_POINTLIST ? count
		: type == D3DPT_LINESTRIP ? count + 1 : count + 2;
	return m_renderer.Draw(m_state, { type, count, static_cast<INT>(start), 0, vertices, 0, nullptr, nullptr, 0, D3DFMT_INDEX16, false });
}

__declspec(noinline) HRESULT Device::DrawIndexedPrimitive(D3DPRIMITIVETYPE type, INT base, UINT least, UINT vertices, UINT start, UINT count)
{
	KeepSeparate(Mark_DrawIndexed);
	const D3DFORMAT format = m_state.indices ? m_state.indices->IndexFormat() : D3DFMT_INDEX16;
	return m_renderer.Draw(m_state, { type, count, base, least, vertices, start, nullptr, nullptr, 0, format, true });
}

HRESULT Device::DrawFromMemory(DrawCall call)
{
	const HRESULT result = m_renderer.Draw(m_state, call);
	m_state.streams[0] = Stream();

	if (call.indexed)
		m_state.indices.Set(nullptr);

	return result;
}

__declspec(noinline) HRESULT Device::DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT count, const void* data, UINT stride)
{
	KeepSeparate(Mark_DrawMemory);

	if (data == nullptr)
		return D3DERR_INVALIDCALL;

	const UINT vertices = type == D3DPT_TRIANGLELIST ? count * 3 : type == D3DPT_LINELIST ? count * 2 : type == D3DPT_POINTLIST ? count
		: type == D3DPT_LINESTRIP ? count + 1 : count + 2;
	return DrawFromMemory({ type, count, 0, 0, vertices, 0, nullptr, data, stride, D3DFMT_INDEX16, false });
}

__declspec(noinline) HRESULT Device::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT least, UINT vertices, UINT count, const void* indices,
	D3DFORMAT format, const void* data, UINT stride)
{
	KeepSeparate(Mark_DrawIndexedMemory);

	if (data == nullptr || indices == nullptr)
		return D3DERR_INVALIDCALL;

	return DrawFromMemory({ type, count, 0, least, vertices, 0, indices, data, stride, format, true });
}

HRESULT Device::ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer9*, IDirect3DVertexDeclaration9*, DWORD)
{
	return D3DERR_NOTAVAILABLE;
}

HRESULT Device::CreateVertexDeclaration(const D3DVERTEXELEMENT9* elements, IDirect3DVertexDeclaration9** declaration)
{
	if (elements == nullptr || declaration == nullptr)
		return D3DERR_INVALIDCALL;

	return GiveNew(new Declaration(this, elements), declaration);
}

void Device::Bind(Declaration* declaration)
{
	const bool changed = Written().declaration.Set(declaration);
	Note(Single::Declaration, changed ? Dirty_Programs : 0);
}

__declspec(noinline) HRESULT Device::SetVertexDeclaration(IDirect3DVertexDeclaration9* declaration)
{
	KeepSeparate(Mark_SetDeclaration);
	Bind(As<Declaration>(declaration));
	return D3D_OK;
}

HRESULT Device::GetVertexDeclaration(IDirect3DVertexDeclaration9** declaration)
{
	return Give(m_state.declaration, declaration);
}

__declspec(noinline) HRESULT Device::SetFVF(DWORD fvf)
{
	KeepSeparate(Mark_SetFvf);

	if (fvf == 0)
		return D3D_OK;

	for (Declaration* const known : m_fvfDeclarations)
	{
		if (known->Fvf() != fvf)
			continue;

		Bind(known);
		return D3D_OK;
	}

	m_fvfDeclarations.push_back(new Declaration(this, ElementsOf(fvf).data(), fvf));
	Bind(m_fvfDeclarations.back());
	return D3D_OK;
}

HRESULT Device::GetFVF(DWORD* fvf)
{
	if (fvf == nullptr)
		return D3DERR_INVALIDCALL;

	*fvf = m_state.declaration ? m_state.declaration->Fvf() : 0;
	return D3D_OK;
}

HRESULT Device::CreateVertexShader(const DWORD* tokens, IDirect3DVertexShader9** shader)
{
	if (tokens == nullptr || shader == nullptr)
		return D3DERR_INVALIDCALL;

	VertexShader* const created = new VertexShader(this, m_gpu, tokens);
	created->Translated().Precompile();
	return GiveNew(created, shader);
}

HRESULT Device::SetVertexShader(IDirect3DVertexShader9* shader)
{
	const bool changed = Written().vertexShader.Set(As<VertexShader>(shader));
	Note(Single::VertexShader, changed ? Dirty_Programs : 0);
	return D3D_OK;
}

HRESULT Device::GetVertexShader(IDirect3DVertexShader9** shader)
{
	return Give(m_state.vertexShader, shader);
}

HRESULT Device::SetVertexShaderConstantF(UINT start, const float* values, UINT count)
{
	if (values == nullptr || start + count > kVertexFloats)
		return D3DERR_INVALIDCALL;

	std::memcpy(Written().vertex.floats[start], values, count * 4 * sizeof(float));

	if (IsRecording())
		m_recording->Mask().vertex.floats.SetRange(start, count);

	Note(Dirty_VertexFloats);
	return D3D_OK;
}

HRESULT Device::GetVertexShaderConstantF(UINT start, float* values, UINT count)
{
	return start >= kVertexFloats ? D3DERR_INVALIDCALL : Read(m_state.vertex.floats[start], values, start * 4, count * 4, kVertexFloats * 4);
}

HRESULT Device::SetVertexShaderConstantI(UINT start, const int* values, UINT count)
{
	if (values == nullptr || start + count > kFlowConstants)
		return D3DERR_INVALIDCALL;

	std::memcpy(Written().vertex.integers[start], values, count * 4 * sizeof(int));

	if (IsRecording())
		m_recording->Mask().vertex.integers.SetRange(start, count);

	Note(Dirty_Flow);
	return D3D_OK;
}

HRESULT Device::GetVertexShaderConstantI(UINT start, int* values, UINT count)
{
	return start >= kFlowConstants ? D3DERR_INVALIDCALL
		: Read(m_state.vertex.integers[start], values, start * 4, count * 4, kFlowConstants * 4);
}

HRESULT Device::SetVertexShaderConstantB(UINT start, const BOOL* values, UINT count)
{
	if (values == nullptr || start + count > kFlowConstants)
		return D3DERR_INVALIDCALL;

	std::memcpy(Written().vertex.booleans + start, values, count * sizeof(BOOL));

	if (IsRecording())
		m_recording->Mask().vertex.booleans.SetRange(start, count);

	Note(Dirty_Flow);
	return D3D_OK;
}

HRESULT Device::GetVertexShaderConstantB(UINT start, BOOL* values, UINT count)
{
	return Read(m_state.vertex.booleans + start, values, start, count, kFlowConstants);
}

HRESULT Device::SetStreamSource(UINT slot, IDirect3DVertexBuffer9* buffer, UINT offset, UINT stride)
{
	if (slot >= kStreams)
		return D3DERR_INVALIDCALL;

	Stream& stream = Written().streams[slot];
	stream.buffer.Set(As<VertexBuffer>(buffer));
	stream.offset = offset;
	stream.stride = stride;

	if (IsRecording())
		m_recording->Mask().streams.Set(slot);

	return D3D_OK;
}

HRESULT Device::GetStreamSource(UINT slot, IDirect3DVertexBuffer9** buffer, UINT* offset, UINT* stride)
{
	if (slot >= kStreams || offset == nullptr || stride == nullptr)
		return D3DERR_INVALIDCALL;

	*offset = m_state.streams[slot].offset;
	*stride = m_state.streams[slot].stride;
	return Give(m_state.streams[slot].buffer, buffer);
}

HRESULT Device::SetStreamSourceFreq(UINT slot, UINT frequency)
{
	if (slot >= kStreams)
		return D3DERR_INVALIDCALL;

	Written().frequencies[slot] = frequency;

	if (IsRecording())
		m_recording->Mask().frequencies.Set(slot);

	Note(Dirty_Programs);
	return D3D_OK;
}

HRESULT Device::GetStreamSourceFreq(UINT slot, UINT* frequency)
{
	if (slot >= kStreams || frequency == nullptr)
		return D3DERR_INVALIDCALL;

	*frequency = m_state.frequencies[slot];
	return D3D_OK;
}

HRESULT Device::SetIndices(IDirect3DIndexBuffer9* buffer)
{
	Written().indices.Set(As<IndexBuffer>(buffer));
	Note(Single::Indices, 0);
	return D3D_OK;
}

HRESULT Device::GetIndices(IDirect3DIndexBuffer9** buffer)
{
	return Give(m_state.indices, buffer);
}

HRESULT Device::CreatePixelShader(const DWORD* tokens, IDirect3DPixelShader9** shader)
{
	if (tokens == nullptr || shader == nullptr)
		return D3DERR_INVALIDCALL;

	PixelShader* const created = new PixelShader(this, m_gpu, tokens);
	created->Translated().Shader();
	return GiveNew(created, shader);
}

HRESULT Device::SetPixelShader(IDirect3DPixelShader9* shader)
{
	const bool changed = Written().pixelShader.Set(As<PixelShader>(shader));
	Note(Single::PixelShader, changed ? Dirty_Programs : 0);
	return D3D_OK;
}

HRESULT Device::GetPixelShader(IDirect3DPixelShader9** shader)
{
	return Give(m_state.pixelShader, shader);
}

HRESULT Device::SetPixelShaderConstantF(UINT start, const float* values, UINT count)
{
	if (values == nullptr || start + count > kPixelFloats)
		return D3DERR_INVALIDCALL;

	std::memcpy(Written().pixel.floats[start], values, count * 4 * sizeof(float));

	if (IsRecording())
		m_recording->Mask().pixel.floats.SetRange(start, count);

	Note(Dirty_PixelFloats);
	return D3D_OK;
}

HRESULT Device::GetPixelShaderConstantF(UINT start, float* values, UINT count)
{
	return start >= kPixelFloats ? D3DERR_INVALIDCALL : Read(m_state.pixel.floats[start], values, start * 4, count * 4, kPixelFloats * 4);
}

HRESULT Device::SetPixelShaderConstantI(UINT start, const int* values, UINT count)
{
	if (values == nullptr || start + count > kFlowConstants)
		return D3DERR_INVALIDCALL;

	std::memcpy(Written().pixel.integers[start], values, count * 4 * sizeof(int));

	if (IsRecording())
		m_recording->Mask().pixel.integers.SetRange(start, count);

	Note(Dirty_Flow);
	return D3D_OK;
}

HRESULT Device::GetPixelShaderConstantI(UINT start, int* values, UINT count)
{
	return start >= kFlowConstants ? D3DERR_INVALIDCALL
		: Read(m_state.pixel.integers[start], values, start * 4, count * 4, kFlowConstants * 4);
}

HRESULT Device::SetPixelShaderConstantB(UINT start, const BOOL* values, UINT count)
{
	if (values == nullptr || start + count > kFlowConstants)
		return D3DERR_INVALIDCALL;

	std::memcpy(Written().pixel.booleans + start, values, count * sizeof(BOOL));

	if (IsRecording())
		m_recording->Mask().pixel.booleans.SetRange(start, count);

	Note(Dirty_Flow);
	return D3D_OK;
}

HRESULT Device::GetPixelShaderConstantB(UINT start, BOOL* values, UINT count)
{
	return Read(m_state.pixel.booleans + start, values, start, count, kFlowConstants);
}

HRESULT Device::DrawRectPatch(UINT, const float*, const D3DRECTPATCH_INFO*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::DrawTriPatch(UINT, const float*, const D3DTRIPATCH_INFO*)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::DeletePatch(UINT)
{
	return D3DERR_INVALIDCALL;
}

HRESULT Device::CreateQuery(D3DQUERYTYPE type, IDirect3DQuery9** query)
{
	if (!Query::Supports(type))
		return D3DERR_NOTAVAILABLE;

	return query == nullptr ? D3D_OK : GiveNew(new Query(this, m_gpu, type), query);
}

}
