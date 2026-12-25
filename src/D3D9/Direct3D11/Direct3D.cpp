#include "D3D9/Direct3D11/Direct3D.h"

#include "D3D9/Direct3D11/Device.h"
#include "D3D9/Direct3D11/Direct3D11.h"
#include "D3D9/Direct3D11/Formats.h"
#include "D3D9/Direct3D11/OwnMethods.h"

#include <cstdint>

namespace {

constexpr size_t kDirect3DMethods = 17;
constexpr uint32_t kCreateDeviceMark = 0x300;
constexpr uint16_t kPrecisionMask = 0x0300;

// Windows' Direct3D 9 leaves the thread at single precision unless asked not to, and the game's own arithmetic runs on that.
void UseSinglePrecision()
{
	uint16_t control = 0;
	__asm fnstcw control
	control &= static_cast<uint16_t>(~kPrecisionMask);
	__asm fldcw control
}

}

namespace Device11 {

Direct3D::Direct3D(IDirect3D9* windows, const Gpu& gpu)
	: m_windows(windows)
	, m_gpu(gpu)
{
	OwnMethods::Register(this, kDirect3DMethods);
}

Direct3D::~Direct3D()
{
	m_windows->Release();
}

HRESULT Direct3D::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3D9>(this, id == __uuidof(IUnknown) || id == __uuidof(IDirect3D9), out);
}

HRESULT Direct3D::RegisterSoftwareDevice(void* initialise)
{
	return m_windows->RegisterSoftwareDevice(initialise);
}

UINT Direct3D::GetAdapterCount()
{
	return m_windows->GetAdapterCount();
}

HRESULT Direct3D::GetAdapterIdentifier(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9* identifier)
{
	return m_windows->GetAdapterIdentifier(adapter, flags, identifier);
}

UINT Direct3D::GetAdapterModeCount(UINT adapter, D3DFORMAT format)
{
	return m_windows->GetAdapterModeCount(adapter, format);
}

HRESULT Direct3D::EnumAdapterModes(UINT adapter, D3DFORMAT format, UINT index, D3DDISPLAYMODE* mode)
{
	return m_windows->EnumAdapterModes(adapter, format, index, mode);
}

HRESULT Direct3D::GetAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE* mode)
{
	return m_windows->GetAdapterDisplayMode(adapter, mode);
}

HRESULT Direct3D::CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT back, BOOL windowed)
{
	return m_windows->CheckDeviceType(adapter, type, screen, back, windowed);
}

HRESULT Direct3D::CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT format)
{
	const FormatInfo* const info = FindFormat(format);
	const bool isBuffer = resource == D3DRTYPE_VERTEXBUFFER || resource == D3DRTYPE_INDEXBUFFER;
	const bool isKnown = isBuffer || (info != nullptr && (!info->isDepth || resource == D3DRTYPE_SURFACE));
	const bool isAsked = resource == D3DRTYPE_CUBETEXTURE || resource == D3DRTYPE_VOLUMETEXTURE || resource == D3DRTYPE_VOLUME ||
		(usage & (D3DUSAGE_QUERY_SRGBREAD | D3DUSAGE_QUERY_SRGBWRITE | D3DUSAGE_QUERY_VERTEXTEXTURE)) != 0;

	if (!isKnown || isAsked || ((usage & D3DUSAGE_RENDERTARGET) != 0 && info != nullptr && info->expansion != Expansion::None))
		return D3DERR_NOTAVAILABLE;

	return m_windows->CheckDeviceFormat(adapter, type, screen, usage, resource, format);
}

HRESULT Direct3D::CheckDeviceMultiSampleType(UINT adapter, D3DDEVTYPE type, D3DFORMAT format, BOOL windowed, D3DMULTISAMPLE_TYPE multisample,
	DWORD* quality)
{
	return m_windows->CheckDeviceMultiSampleType(adapter, type, format, windowed, multisample, quality);
}

HRESULT Direct3D::CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT target, D3DFORMAT depth)
{
	return m_windows->CheckDepthStencilMatch(adapter, type, screen, target, depth);
}

HRESULT Direct3D::CheckDeviceFormatConversion(UINT adapter, D3DDEVTYPE type, D3DFORMAT source, D3DFORMAT target)
{
	return m_windows->CheckDeviceFormatConversion(adapter, type, source, target);
}

HRESULT Direct3D::GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS9* caps)
{
	const HRESULT result = m_windows->GetDeviceCaps(adapter, type, caps);

	if (FAILED(result))
		return result;

	caps->TextureCaps &= ~static_cast<DWORD>(D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_VOLUMEMAP | D3DPTEXTURECAPS_MIPCUBEMAP |
		D3DPTEXTURECAPS_MIPVOLUMEMAP);
	caps->VertexTextureFilterCaps = 0;
	return result;
}

HMONITOR Direct3D::GetAdapterMonitor(UINT adapter)
{
	return m_windows->GetAdapterMonitor(adapter);
}

__declspec(noinline) HRESULT Direct3D::CreateDevice(UINT adapter, D3DDEVTYPE type, HWND focus, DWORD behaviour,
	D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device)
{
	KeepSeparate(kCreateDeviceMark);

	if (parameters == nullptr || device == nullptr)
		return D3DERR_INVALIDCALL;

	Device* const created = new Device(m_gpu, this, { adapter, type, focus, behaviour });
	const HRESULT result = created->Start(*parameters);

	if (FAILED(result))
	{
		created->Release();
		Direct3D11::OnDeviceRefused(result);
		return m_windows->CreateDevice(adapter, type, focus, behaviour, parameters, device);
	}

	if ((behaviour & D3DCREATE_FPU_PRESERVE) == 0)
		UseSinglePrecision();

	*device = created;
	return D3D_OK;
}

}
