#include "D3D9/Direct3D11/PipelineState.h"

#include <cstring>

namespace {

using namespace Device11;

struct Value
{
	DWORD state;
	DWORD value;
};

constexpr DWORD kOne = 0x3F800000;
constexpr int kViewIndex = 0;
constexpr int kProjectionIndex = 1;
constexpr int kFirstTextureIndex = 2;
constexpr int kWorldIndex = 10;

constexpr Value kRenderDefaults[] = {
	{ D3DRS_ZENABLE, D3DZB_TRUE }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_SHADEMODE, D3DSHADE_GOURAUD }, { D3DRS_ZWRITEENABLE, TRUE },
	{ D3DRS_LASTPIXEL, TRUE }, { D3DRS_SRCBLEND, D3DBLEND_ONE }, { D3DRS_DESTBLEND, D3DBLEND_ZERO }, { D3DRS_CULLMODE, D3DCULL_CCW },
	{ D3DRS_ZFUNC, D3DCMP_LESSEQUAL }, { D3DRS_ALPHAFUNC, D3DCMP_ALWAYS }, { D3DRS_FOGEND, kOne }, { D3DRS_FOGDENSITY, kOne },
	{ D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP }, { D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP }, { D3DRS_STENCILPASS, D3DSTENCILOP_KEEP },
	{ D3DRS_STENCILFUNC, D3DCMP_ALWAYS }, { D3DRS_STENCILMASK, 0xFFFFFFFF }, { D3DRS_STENCILWRITEMASK, 0xFFFFFFFF },
	{ D3DRS_TEXTUREFACTOR, 0xFFFFFFFF }, { D3DRS_CLIPPING, TRUE }, { D3DRS_LIGHTING, TRUE }, { D3DRS_COLORVERTEX, TRUE },
	{ D3DRS_LOCALVIEWER, TRUE }, { D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1 }, { D3DRS_SPECULARMATERIALSOURCE, D3DMCS_COLOR2 },
	{ D3DRS_POINTSIZE, kOne }, { D3DRS_POINTSIZE_MIN, kOne }, { D3DRS_POINTSCALE_A, kOne }, { D3DRS_MULTISAMPLEANTIALIAS, TRUE },
	{ D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF }, { D3DRS_PATCHEDGESTYLE, D3DPATCHEDGE_DISCRETE }, { D3DRS_POINTSIZE_MAX, 0x42800000 },
	{ D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_POSITIONDEGREE, D3DDEGREE_CUBIC },
	{ D3DRS_NORMALDEGREE, D3DDEGREE_LINEAR }, { D3DRS_MINTESSELLATIONLEVEL, kOne }, { D3DRS_MAXTESSELLATIONLEVEL, kOne },
	{ D3DRS_ADAPTIVETESS_Z, kOne }, { D3DRS_CCW_STENCILFAIL, D3DSTENCILOP_KEEP }, { D3DRS_CCW_STENCILZFAIL, D3DSTENCILOP_KEEP },
	{ D3DRS_CCW_STENCILPASS, D3DSTENCILOP_KEEP }, { D3DRS_CCW_STENCILFUNC, D3DCMP_ALWAYS }, { D3DRS_COLORWRITEENABLE1, 15 },
	{ D3DRS_COLORWRITEENABLE2, 15 }, { D3DRS_COLORWRITEENABLE3, 15 }, { D3DRS_BLENDFACTOR, 0xFFFFFFFF },
	{ D3DRS_SRCBLENDALPHA, D3DBLEND_ONE }, { D3DRS_DESTBLENDALPHA, D3DBLEND_ZERO }, { D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD },
};

constexpr Value kSamplerDefaults[] = {
	{ D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP }, { D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP },
	{ D3DSAMP_MAGFILTER, D3DTEXF_POINT }, { D3DSAMP_MINFILTER, D3DTEXF_POINT }, { D3DSAMP_MAXANISOTROPY, 1 },
};

constexpr Value kStageDefaults[] = {
	{ D3DTSS_COLOROP, D3DTOP_DISABLE }, { D3DTSS_COLORARG1, D3DTA_TEXTURE }, { D3DTSS_COLORARG2, D3DTA_CURRENT },
	{ D3DTSS_ALPHAOP, D3DTOP_DISABLE }, { D3DTSS_ALPHAARG1, D3DTA_TEXTURE }, { D3DTSS_ALPHAARG2, D3DTA_CURRENT },
	{ D3DTSS_COLORARG0, D3DTA_CURRENT }, { D3DTSS_ALPHAARG0, D3DTA_CURRENT }, { D3DTSS_RESULTARG, D3DTA_CURRENT },
};

void CopyConstants(const ConstantMask& mask, const ShaderConstants& from, ShaderConstants& to)
{
	mask.floats.ForEach([&](unsigned index) { std::memcpy(to.floats[index], from.floats[index], sizeof(to.floats[index])); });
	mask.integers.ForEach([&](unsigned index) { std::memcpy(to.integers[index], from.integers[index], sizeof(to.integers[index])); });
	mask.booleans.ForEach([&](unsigned index) { to.booleans[index] = from.booleans[index]; });
}

void CopySingle(Single single, const PipelineState& from, PipelineState& to)
{
	switch (single)
	{
	case Single::VertexShader: to.vertexShader = from.vertexShader; return;
	case Single::PixelShader: to.pixelShader = from.pixelShader; return;
	case Single::Declaration: to.declaration = from.declaration; return;
	case Single::Indices: to.indices = from.indices; return;
	case Single::Viewport: to.viewport = from.viewport; return;
	case Single::Scissor: to.scissor = from.scissor; return;
	case Single::Material: to.material = from.material; return;
	default: return;
	}
}

}

PipelineState::PipelineState()
{
	for (const Value& entry : kRenderDefaults)
		render[entry.state] = entry.value;

	for (DWORD(&sampler)[kSamplerStates] : samplers)
	{
		for (const Value& entry : kSamplerDefaults)
			sampler[entry.state] = entry.value;
	}

	for (UINT stage = 0; stage < kStages; ++stage)
	{
		for (const Value& entry : kStageDefaults)
			stages[stage][entry.state] = entry.value;

		stages[stage][D3DTSS_TEXCOORDINDEX] = stage;
	}

	stages[0][D3DTSS_COLOROP] = D3DTOP_MODULATE;
	stages[0][D3DTSS_ALPHAOP] = D3DTOP_SELECTARG1;

	for (UINT& frequency : frequencies)
		frequency = 1;

	for (D3DMATRIX& transform : transforms)
		transform._11 = transform._22 = transform._33 = transform._44 = 1.0f;
}

void ConstantMask::SetAll()
{
	floats.SetAll();
	integers.SetAll();
	booleans.SetAll();
}

StateMask StateMask::Of(D3DSTATEBLOCKTYPE type)
{
	StateMask mask;
	mask.render.SetAll();
	mask.samplers.SetAll();
	mask.stages.SetAll();

	if (type != D3DSBT_PIXELSTATE)
	{
		mask.vertex.SetAll();
		mask.frequencies.SetAll();
		mask.Mark(Single::VertexShader);
		mask.Mark(Single::Declaration);
	}

	if (type != D3DSBT_VERTEXSTATE)
	{
		mask.pixel.SetAll();
		mask.Mark(Single::PixelShader);
	}

	if (type != D3DSBT_ALL)
		return mask;

	mask.textures.SetAll();
	mask.streams.SetAll();
	mask.transforms.SetAll();
	mask.singles.SetAll();
	return mask;
}

int Device11::TransformIndex(D3DTRANSFORMSTATETYPE state)
{
	if (state == D3DTS_VIEW)
		return kViewIndex;

	if (state == D3DTS_PROJECTION)
		return kProjectionIndex;

	if (state >= D3DTS_TEXTURE0 && state <= D3DTS_TEXTURE7)
		return kFirstTextureIndex + state - D3DTS_TEXTURE0;

	return state == D3DTS_WORLD ? kWorldIndex : -1;
}

void Device11::CopyState(const StateMask& mask, const PipelineState& from, PipelineState& to)
{
	mask.render.ForEach([&](unsigned index) { to.render[index] = from.render[index]; });
	mask.samplers.ForEach([&](unsigned index) { to.samplers[0][index] = from.samplers[0][index]; });
	mask.stages.ForEach([&](unsigned index) { to.stages[0][index] = from.stages[0][index]; });
	mask.textures.ForEach([&](unsigned index) { to.textures[index] = from.textures[index]; });
	mask.streams.ForEach([&](unsigned index) { to.streams[index] = from.streams[index]; });
	mask.frequencies.ForEach([&](unsigned index) { to.frequencies[index] = from.frequencies[index]; });
	CopyConstants(mask.vertex, from.vertex, to.vertex);
	CopyConstants(mask.pixel, from.pixel, to.pixel);
	mask.transforms.ForEach([&](unsigned index) { to.transforms[index] = from.transforms[index]; });
	mask.singles.ForEach([&](unsigned index) { CopySingle(static_cast<Single>(index), from, to); });
}
