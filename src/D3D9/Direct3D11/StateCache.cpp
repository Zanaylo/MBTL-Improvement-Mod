#include "D3D9/Direct3D11/StateCache.h"

#include <cfloat>

namespace {

constexpr float kOnlyFirstLevel = 0.25f;
constexpr UINT kMostAnisotropy = 16;

D3D11_BLEND BlendOf(DWORD blend)
{
	switch (blend)
	{
	case D3DBLEND_ZERO: return D3D11_BLEND_ZERO;
	case D3DBLEND_SRCCOLOR: return D3D11_BLEND_SRC_COLOR;
	case D3DBLEND_INVSRCCOLOR: return D3D11_BLEND_INV_SRC_COLOR;
	case D3DBLEND_SRCALPHA:
	case D3DBLEND_BOTHSRCALPHA: return D3D11_BLEND_SRC_ALPHA;
	case D3DBLEND_INVSRCALPHA:
	case D3DBLEND_BOTHINVSRCALPHA: return D3D11_BLEND_INV_SRC_ALPHA;
	case D3DBLEND_DESTALPHA: return D3D11_BLEND_DEST_ALPHA;
	case D3DBLEND_INVDESTALPHA: return D3D11_BLEND_INV_DEST_ALPHA;
	case D3DBLEND_DESTCOLOR: return D3D11_BLEND_DEST_COLOR;
	case D3DBLEND_INVDESTCOLOR: return D3D11_BLEND_INV_DEST_COLOR;
	case D3DBLEND_SRCALPHASAT: return D3D11_BLEND_SRC_ALPHA_SAT;
	case D3DBLEND_BLENDFACTOR: return D3D11_BLEND_BLEND_FACTOR;
	case D3DBLEND_INVBLENDFACTOR: return D3D11_BLEND_INV_BLEND_FACTOR;
	default: return D3D11_BLEND_ONE;
	}
}

D3D11_BLEND AlphaBlendOf(DWORD blend)
{
	switch (blend)
	{
	case D3DBLEND_SRCCOLOR: return D3D11_BLEND_SRC_ALPHA;
	case D3DBLEND_INVSRCCOLOR: return D3D11_BLEND_INV_SRC_ALPHA;
	case D3DBLEND_DESTCOLOR: return D3D11_BLEND_DEST_ALPHA;
	case D3DBLEND_INVDESTCOLOR: return D3D11_BLEND_INV_DEST_ALPHA;
	case D3DBLEND_SRCALPHASAT: return D3D11_BLEND_ONE;
	default: return BlendOf(blend);
	}
}

template <typename Enum>
Enum Same(DWORD value, DWORD least, DWORD most, Enum fallback)
{
	return value >= least && value <= most ? static_cast<Enum>(value) : fallback;
}

D3D11_BLEND_OP BlendOperation(DWORD operation)
{
	return Same(operation, D3DBLENDOP_ADD, D3DBLENDOP_MAX, D3D11_BLEND_OP_ADD);
}

D3D11_COMPARISON_FUNC Comparison(DWORD function)
{
	return Same(function, D3DCMP_NEVER, D3DCMP_ALWAYS, D3D11_COMPARISON_ALWAYS);
}

D3D11_STENCIL_OP StencilOperation(DWORD operation)
{
	return Same(operation, D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR, D3D11_STENCIL_OP_KEEP);
}

D3D11_TEXTURE_ADDRESS_MODE Address(DWORD mode)
{
	return Same(mode, D3DTADDRESS_WRAP, D3DTADDRESS_MIRRORONCE, D3D11_TEXTURE_ADDRESS_WRAP);
}

D3D11_DEPTH_STENCILOP_DESC StencilSide(const DWORD* render, D3DRENDERSTATETYPE fail, D3DRENDERSTATETYPE depthFail, D3DRENDERSTATETYPE pass,
	D3DRENDERSTATETYPE function)
{
	return { StencilOperation(render[fail]), StencilOperation(render[depthFail]), StencilOperation(render[pass]),
		Comparison(render[function]) };
}

D3D11_FILTER Filter(DWORD min, DWORD mag, DWORD mip)
{
	if (min == D3DTEXF_ANISOTROPIC || mag == D3DTEXF_ANISOTROPIC)
		return D3D11_FILTER_ANISOTROPIC;

	const UINT minBit = min >= D3DTEXF_LINEAR ? 0x10 : 0;
	const UINT magBit = mag >= D3DTEXF_LINEAR ? 0x4 : 0;
	const UINT mipBit = mip >= D3DTEXF_LINEAR ? 0x1 : 0;
	return static_cast<D3D11_FILTER>(minBit | magBit | mipBit);
}

}

namespace Device11 {

float FloatOf(DWORD bits)
{
	float value = 0.0f;
	std::memcpy(&value, &bits, sizeof(value));
	return value;
}

void ColourOf(D3DCOLOR colour, float (&out)[4])
{
	out[0] = static_cast<float>(colour >> 16 & 0xFF) / 255.0f;
	out[1] = static_cast<float>(colour >> 8 & 0xFF) / 255.0f;
	out[2] = static_cast<float>(colour & 0xFF) / 255.0f;
	out[3] = static_cast<float>(colour >> 24) / 255.0f;
}

ID3D11BlendState* StateCache::Blend(const PipelineState& state)
{
	const DWORD* const render = state.render;
	const bool separate = render[D3DRS_SEPARATEALPHABLENDENABLE] != 0;
	D3D11_BLEND_DESC desc;
	std::memset(&desc, 0, sizeof(desc));
	desc.IndependentBlendEnable = TRUE;

	D3D11_RENDER_TARGET_BLEND_DESC target;
	std::memset(&target, 0, sizeof(target));
	target.BlendEnable = render[D3DRS_ALPHABLENDENABLE] != 0;
	target.SrcBlend = D3D11_BLEND_ONE;
	target.DestBlend = D3D11_BLEND_ZERO;
	target.BlendOp = D3D11_BLEND_OP_ADD;
	target.SrcBlendAlpha = D3D11_BLEND_ONE;
	target.DestBlendAlpha = D3D11_BLEND_ZERO;
	target.BlendOpAlpha = D3D11_BLEND_OP_ADD;

	if (target.BlendEnable)
	{
		const DWORD source = render[D3DRS_SRCBLEND];
		const DWORD destination = source == D3DBLEND_BOTHSRCALPHA ? D3DBLEND_INVSRCALPHA
			: source == D3DBLEND_BOTHINVSRCALPHA ? D3DBLEND_SRCALPHA : render[D3DRS_DESTBLEND];
		target.SrcBlend = BlendOf(source);
		target.DestBlend = BlendOf(destination);
		target.BlendOp = BlendOperation(render[D3DRS_BLENDOP]);
		target.SrcBlendAlpha = AlphaBlendOf(separate ? render[D3DRS_SRCBLENDALPHA] : source);
		target.DestBlendAlpha = AlphaBlendOf(separate ? render[D3DRS_DESTBLENDALPHA] : destination);
		target.BlendOpAlpha = BlendOperation(separate ? render[D3DRS_BLENDOPALPHA] : render[D3DRS_BLENDOP]);
	}

	static const D3DRENDERSTATETYPE kMasks[] = { D3DRS_COLORWRITEENABLE, D3DRS_COLORWRITEENABLE1, D3DRS_COLORWRITEENABLE2,
		D3DRS_COLORWRITEENABLE3 };

	for (int index = 0; index < 4; ++index)
	{
		desc.RenderTarget[index] = target;
		desc.RenderTarget[index].RenderTargetWriteMask = static_cast<UINT8>(render[kMasks[index]] & 15);
	}

	return m_blend.Get(desc, [&](ID3D11BlendState** out) { m_gpu.device->CreateBlendState(&desc, out); });
}

ID3D11DepthStencilState* StateCache::Depth(const PipelineState& state, bool hasDepth)
{
	const DWORD* const render = state.render;
	D3D11_DEPTH_STENCIL_DESC desc;
	std::memset(&desc, 0, sizeof(desc));
	desc.DepthEnable = hasDepth && render[D3DRS_ZENABLE] != D3DZB_FALSE;
	desc.DepthWriteMask = desc.DepthEnable && render[D3DRS_ZWRITEENABLE] != 0 ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
	desc.DepthFunc = Comparison(render[D3DRS_ZFUNC]);
	desc.StencilEnable = hasDepth && render[D3DRS_STENCILENABLE] != 0;
	desc.StencilReadMask = static_cast<UINT8>(render[D3DRS_STENCILMASK]);
	desc.StencilWriteMask = static_cast<UINT8>(render[D3DRS_STENCILWRITEMASK]);
	desc.FrontFace = StencilSide(render, D3DRS_STENCILFAIL, D3DRS_STENCILZFAIL, D3DRS_STENCILPASS, D3DRS_STENCILFUNC);
	desc.BackFace = render[D3DRS_TWOSIDEDSTENCILMODE] == 0 ? desc.FrontFace
		: StencilSide(render, D3DRS_CCW_STENCILFAIL, D3DRS_CCW_STENCILZFAIL, D3DRS_CCW_STENCILPASS, D3DRS_CCW_STENCILFUNC);

	return m_depth.Get(desc, [&](ID3D11DepthStencilState** out) { m_gpu.device->CreateDepthStencilState(&desc, out); });
}

ID3D11RasterizerState* StateCache::Rasterizer(const PipelineState& state, UINT depthBits, bool clipsDepth, bool multisampled)
{
	const DWORD* const render = state.render;
	D3D11_RASTERIZER_DESC desc;
	std::memset(&desc, 0, sizeof(desc));
	desc.FillMode = render[D3DRS_FILLMODE] == D3DFILL_WIREFRAME ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
	desc.CullMode = render[D3DRS_CULLMODE] == D3DCULL_CW ? D3D11_CULL_FRONT
		: render[D3DRS_CULLMODE] == D3DCULL_CCW ? D3D11_CULL_BACK : D3D11_CULL_NONE;
	desc.DepthBias = static_cast<INT>(FloatOf(render[D3DRS_DEPTHBIAS]) * static_cast<float>(1u << depthBits));
	desc.SlopeScaledDepthBias = FloatOf(render[D3DRS_SLOPESCALEDEPTHBIAS]);
	desc.DepthClipEnable = clipsDepth && render[D3DRS_CLIPPING] != 0;
	desc.ScissorEnable = TRUE;
	desc.MultisampleEnable = multisampled && render[D3DRS_MULTISAMPLEANTIALIAS] != 0;

	return m_rasterizer.Get(desc, [&](ID3D11RasterizerState** out) { m_gpu.device->CreateRasterizerState(&desc, out); });
}

// With no mip filter Direct3D 9 still minifies; a MaxLOD of 0 would make Direct3D 11 use the magnifying filter for it.
ID3D11SamplerState* StateCache::Sampler(const DWORD* states)
{
	D3D11_SAMPLER_DESC desc;
	std::memset(&desc, 0, sizeof(desc));
	const DWORD mip = states[D3DSAMP_MIPFILTER];
	const DWORD anisotropy = states[D3DSAMP_MAXANISOTROPY];
	desc.Filter = Filter(states[D3DSAMP_MINFILTER], states[D3DSAMP_MAGFILTER], mip);
	desc.AddressU = Address(states[D3DSAMP_ADDRESSU]);
	desc.AddressV = Address(states[D3DSAMP_ADDRESSV]);
	desc.AddressW = Address(states[D3DSAMP_ADDRESSW]);
	desc.MipLODBias = mip == D3DTEXF_NONE ? 0.0f : FloatOf(states[D3DSAMP_MIPMAPLODBIAS]);
	desc.MaxAnisotropy = anisotropy < 1 ? 1 : anisotropy > kMostAnisotropy ? kMostAnisotropy : anisotropy;
	desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	ColourOf(states[D3DSAMP_BORDERCOLOR], desc.BorderColor);
	desc.MinLOD = mip == D3DTEXF_NONE ? 0.0f : static_cast<float>(states[D3DSAMP_MAXMIPLEVEL]);
	desc.MaxLOD = mip == D3DTEXF_NONE ? kOnlyFirstLevel : FLT_MAX;

	return m_sampler.Get(desc, [&](ID3D11SamplerState** out) { m_gpu.device->CreateSamplerState(&desc, out); });
}

}
