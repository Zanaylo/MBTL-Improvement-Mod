#include "D3D9/Direct3D11/Painter.h"

#include "D3D9/Direct3D11/ShaderCompiler.h"

#include <cfloat>
#include <cstring>

namespace {

constexpr UINT kCorners = 4;

struct Constants
{
	float from[4];
	float depth[4];
};

constexpr const char* kSource = R"(
cbuffer Place : register(b0) { float4 from; float4 depth; };
Texture2D picture : register(t0);
SamplerState pictureSampler : register(s0);
struct Corner { float2 at : AT; float4 position : SV_Position; };
#ifdef VERTEX
Corner main(uint index : SV_VertexID)
{
	const float2 side = float2(index & 1, index >> 1);
	Corner corner;
	corner.at = lerp(from.xy, from.zw, side);
	corner.position = float4(side.x * 2.0 - 1.0, 1.0 - side.y * 2.0, depth.x, 1.0);
	return corner;
}
#else
float4 main(Corner corner) : SV_Target { return picture.SampleLevel(pictureSampler, corner.at, 0.0); }
#endif
)";

bool SameSize(const RECT& a, const RECT& b)
{
	return a.right - a.left == b.right - b.left && a.bottom - a.top == b.bottom - b.top;
}

}

namespace Device11 {

bool Painter::Create()
{
	const D3D_SHADER_MACRO vertex[] = { { "VERTEX", "1" }, { nullptr, nullptr } };
	ComRef<ID3DBlob> vertexCode;
	ComRef<ID3DBlob> copyCode;

	if (!CompileShader(kSource, "vs_5_0", vertex, vertexCode) || !CompileShader(kSource, "ps_5_0", nullptr, copyCode))
		return false;

	D3D11_BUFFER_DESC buffer = {};
	buffer.ByteWidth = sizeof(Constants);
	buffer.Usage = D3D11_USAGE_DYNAMIC;
	buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	D3D11_SAMPLER_DESC sampler = {};
	sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sampler.MaxAnisotropy = 1;
	sampler.MaxLOD = FLT_MAX;
	D3D11_SAMPLER_DESC linear = sampler;
	linear.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;

	D3D11_RASTERIZER_DESC rasterizer = {};
	rasterizer.FillMode = D3D11_FILL_SOLID;
	rasterizer.CullMode = D3D11_CULL_NONE;
	rasterizer.MultisampleEnable = TRUE;

	const D3D11_DEPTH_STENCIL_DESC noDepth = {};
	ID3D11Device* const device = m_gpu.device;

	return SUCCEEDED(device->CreateVertexShader(vertexCode->GetBufferPointer(), vertexCode->GetBufferSize(), nullptr, m_vertex.Out())) &&
		SUCCEEDED(device->CreatePixelShader(copyCode->GetBufferPointer(), copyCode->GetBufferSize(), nullptr, m_copy.Out())) &&
		SUCCEEDED(device->CreateBuffer(&buffer, nullptr, m_constants.Out())) &&
		SUCCEEDED(device->CreateSamplerState(&sampler, m_point.Out())) &&
		SUCCEEDED(device->CreateSamplerState(&linear, m_linear.Out())) &&
		SUCCEEDED(device->CreateRasterizerState(&rasterizer, m_rasterizer.Out())) &&
		SUCCEEDED(device->CreateDepthStencilState(&noDepth, m_noDepth.Out()));
}

void Painter::SetPlace(const RECT& to)
{
	ID3D11DeviceContext1* const context = m_gpu.context;
	ID3D11Buffer* const constants = m_constants.Get();
	const D3D11_VIEWPORT viewport = { static_cast<float>(to.left), static_cast<float>(to.top), static_cast<float>(to.right - to.left),
		static_cast<float>(to.bottom - to.top), 0.0f, 1.0f };

	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	context->VSSetShader(m_vertex.Get(), nullptr, 0);
	context->VSSetConstantBuffers(0, 1, &constants);
	context->RSSetState(m_rasterizer.Get());
	context->RSSetViewports(1, &viewport);
	context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
}

void Painter::Draw(ID3D11ShaderResourceView* view, UINT width, UINT height, const RECT& from, ID3D11RenderTargetView* target, const RECT& to,
	bool smooth)
{
	ID3D11DeviceContext1* const context = m_gpu.context;
	D3D11_MAPPED_SUBRESOURCE mapped = {};

	if (FAILED(context->Map(m_constants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return;

	const Constants constants = { { static_cast<float>(from.left) / width, static_cast<float>(from.top) / height,
		static_cast<float>(from.right) / width, static_cast<float>(from.bottom) / height }, {} };
	std::memcpy(mapped.pData, &constants, sizeof(constants));
	context->Unmap(m_constants.Get(), 0);

	ID3D11SamplerState* const sampler = smooth ? m_linear.Get() : m_point.Get();
	ID3D11ShaderResourceView* const none = nullptr;
	context->PSSetShaderResources(0, 1, &none);
	context->OMSetRenderTargets(1, &target, nullptr);
	SetPlace(to);
	context->OMSetDepthStencilState(m_noDepth.Get(), 0);
	context->PSSetShader(m_copy.Get(), nullptr, 0);
	context->PSSetSamplers(0, 1, &sampler);
	context->PSSetShaderResources(0, 1, &view);
	context->Draw(kCorners, 0);
	context->PSSetShaderResources(0, 1, &none);
}

Painter::Resolved* Painter::Resolve(Image& source)
{
	const DXGI_FORMAT format = source.Format().texture;
	Resolved* found = nullptr;

	for (Resolved& entry : m_resolved)
	{
		if (entry.format == format && entry.width == source.Width(0) && entry.height == source.Height(0))
			found = &entry;
	}

	if (found == nullptr)
	{
		m_resolved.push_back({ format, source.Width(0), source.Height(0), {}, {} });
		found = &m_resolved.back();

		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = found->width;
		desc.Height = found->height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = format;
		desc.SampleDesc.Count = 1;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;

		if (SUCCEEDED(m_gpu.device->CreateTexture2D(&desc, nullptr, found->texture.Out())))
			m_gpu.device->CreateShaderResourceView(found->texture.Get(), nullptr, found->view.Out());
	}

	if (!found->view)
		return nullptr;

	m_gpu.context->ResolveSubresource(found->texture.Get(), 0, source.Texture(), 0, format);
	return found;
}

HRESULT Painter::Copy(Image& source, UINT sourceLevel, const RECT& from, Image& target, UINT targetLevel, const RECT& to, bool smooth)
{
	if (!source.Prepare() || !target.Prepare())
		return D3DERR_INVALIDCALL;

	const bool sameFormat = source.Format().texture == target.Format().texture;
	const bool sameSize = SameSize(from, to);
	target.NoteDrawnInto();

	if (source.Format().isDepth)
	{
		if (!sameFormat || !sameSize || source.Samples() != target.Samples())
			return D3DERR_INVALIDCALL;

		m_gpu.context->CopyResource(target.Texture(), source.Texture());
		return D3D_OK;
	}

	ID3D11Texture2D* pixels = source.Texture();
	ID3D11ShaderResourceView* view = nullptr;

	if (source.Samples() > 1 && !(sameFormat && sameSize && target.Samples() == source.Samples()))
	{
		const Resolved* const resolved = Resolve(source);

		if (resolved == nullptr)
			return D3DERR_INVALIDCALL;

		pixels = resolved->texture.Get();
		view = resolved->view.Get();
	}

	const bool isWholeMultisample = source.Samples() > 1 && target.Samples() == source.Samples() && view == nullptr;

	if (sameFormat && sameSize && isWholeMultisample)
	{
		m_gpu.context->CopyResource(target.Texture(), source.Texture());
		return D3D_OK;
	}

	if (sameFormat && sameSize && target.Samples() == 1)
	{
		const D3D11_BOX box = { static_cast<UINT>(from.left), static_cast<UINT>(from.top), 0, static_cast<UINT>(from.right),
			static_cast<UINT>(from.bottom), 1 };
		m_gpu.context->CopySubresourceRegion(target.Texture(), targetLevel, to.left, to.top, 0, pixels, sourceLevel, &box);
		return D3D_OK;
	}

	if (view == nullptr)
		view = source.View();

	ID3D11RenderTargetView* const targetView = target.Target(targetLevel);

	if (view == nullptr || targetView == nullptr)
		return D3DERR_INVALIDCALL;

	Draw(view, source.Width(sourceLevel), source.Height(sourceLevel), from, targetView, to, smooth);
	return D3D_OK;
}

bool Painter::CopyTo(Image& source, ID3D11Texture2D* target, ID3D11RenderTargetView* targetView, UINT width, UINT height)
{
	if (!source.Prepare())
		return false;

	const RECT from = { 0, 0, static_cast<LONG>(source.Width(0)), static_cast<LONG>(source.Height(0)) };
	const RECT to = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
	const bool same = source.Format().texture == DXGI_FORMAT_B8G8R8A8_UNORM && SameSize(from, to);

	if (same && source.Samples() > 1)
	{
		m_gpu.context->ResolveSubresource(target, 0, source.Texture(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
		return true;
	}

	if (same)
	{
		m_gpu.context->CopyResource(target, source.Texture());
		return true;
	}

	const Resolved* const resolved = source.Samples() > 1 ? Resolve(source) : nullptr;
	ID3D11ShaderResourceView* const view = resolved != nullptr ? resolved->view.Get() : source.View();

	if (view == nullptr)
		return false;

	Draw(view, source.Width(0), source.Height(0), from, targetView, to, !SameSize(from, to));
	return true;
}

ID3D11DepthStencilState* Painter::DepthWriter(UINT flags)
{
	ComRef<ID3D11DepthStencilState>& writer = m_depthWriters[flags & 3];

	if (writer)
		return writer.Get();

	D3D11_DEPTH_STENCIL_DESC desc = {};
	desc.DepthEnable = (flags & D3D11_CLEAR_DEPTH) != 0;
	desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	desc.DepthFunc = D3D11_COMPARISON_ALWAYS;
	desc.StencilEnable = (flags & D3D11_CLEAR_STENCIL) != 0;
	desc.StencilReadMask = 0xFF;
	desc.StencilWriteMask = 0xFF;
	desc.FrontFace = { D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_REPLACE, D3D11_COMPARISON_ALWAYS };
	desc.BackFace = desc.FrontFace;
	m_gpu.device->CreateDepthStencilState(&desc, writer.Out());
	return writer.Get();
}

void Painter::ClearDepth(ID3D11DepthStencilView* view, const RECT& area, UINT flags, float depth, UINT8 stencil)
{
	ID3D11DeviceContext1* const context = m_gpu.context;
	D3D11_MAPPED_SUBRESOURCE mapped = {};

	if (FAILED(context->Map(m_constants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return;

	const Constants constants = { {}, { depth, 0.0f, 0.0f, 0.0f } };
	std::memcpy(mapped.pData, &constants, sizeof(constants));
	context->Unmap(m_constants.Get(), 0);

	context->OMSetRenderTargets(0, nullptr, view);
	SetPlace(area);
	context->OMSetDepthStencilState(DepthWriter(flags), stencil);
	context->PSSetShader(nullptr, nullptr, 0);
	context->Draw(kCorners, 0);
}

}
