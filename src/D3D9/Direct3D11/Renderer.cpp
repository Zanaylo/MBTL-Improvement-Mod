#include "D3D9/Direct3D11/Renderer.h"

#include "D3D9/Direct3D11/Notices.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace {

using namespace Device11;

constexpr UINT kFloatBytes = kVertexFloats * 4 * sizeof(float);
constexpr UINT kMostAreas = 16;

// Direct3D 9 puts pixel centres on whole coordinates and Direct3D 11 half a pixel further.
constexpr float kPixelCentre = 0.5f;

// Measured on an RX 7600: Direct3D 11 rounds a point-sampled coordinate to 1/256 of a texel and Direct3D 9 cuts it, so a
// coordinate a hair below a texel's edge showed the neighbour.
constexpr float kTexelRounding = -1.0f / 512.0f;

struct FlowConstants
{
	int integers[kFlowConstants][4];
	int booleans[kFlowConstants];
};

struct PlaceConstants
{
	float toClip[4];
	D3DMATRIX transform;
};

struct RuleConstants
{
	uint32_t alphaFunction;
	uint32_t alphaReference;
	uint32_t unused[2];
	float textureFactor[4];
	uint32_t missingOnes[kSamplers][4];
	float nudges[kSamplers][4];
};

constexpr float kMissingAttributes[12] = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
constexpr uint32_t kOneBits = 0x3F800000;

enum MissingChannel : uint32_t
{
	Missing_None = 0,
	Missing_BlueAlpha = 1,
	Missing_GreenBlueAlpha = 2,
};

uint32_t MissingOf(const Texture* texture)
{
	if (texture == nullptr)
		return Missing_None;

	switch (texture->Pixels().Shape().format)
	{
	case D3DFMT_G16R16:
	case D3DFMT_G16R16F:
	case D3DFMT_G32R32F:
		return Missing_BlueAlpha;
	case D3DFMT_R16F:
	case D3DFMT_R32F:
		return Missing_GreenBlueAlpha;
	default:
		return Missing_None;
	}
}

SIZE NudgedSize(const DWORD* sampler, const Texture* texture)
{
	const bool isPoint = sampler[D3DSAMP_MAGFILTER] <= D3DTEXF_POINT && sampler[D3DSAMP_MINFILTER] <= D3DTEXF_POINT;

	if (!isPoint || texture == nullptr)
		return {};

	return { static_cast<LONG>(texture->Pixels().Width(0)), static_cast<LONG>(texture->Pixels().Height(0)) };
}

D3DMATRIX Multiply(const D3DMATRIX& a, const D3DMATRIX& b)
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

UINT ElementCount(D3DPRIMITIVETYPE type, UINT primitives)
{
	switch (type)
	{
	case D3DPT_POINTLIST: return primitives;
	case D3DPT_LINELIST: return primitives * 2;
	case D3DPT_LINESTRIP: return primitives + 1;
	case D3DPT_TRIANGLELIST: return primitives * 3;
	default: return primitives + 2;
	}
}

D3D11_PRIMITIVE_TOPOLOGY Topology(D3DPRIMITIVETYPE type)
{
	switch (type)
	{
	case D3DPT_POINTLIST: return D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
	case D3DPT_LINELIST: return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
	case D3DPT_LINESTRIP: return D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
	case D3DPT_TRIANGLESTRIP: return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
	default: return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
	}
}

template <typename Index>
std::pair<UINT, UINT> UsedRange(const Index* indices, UINT count)
{
	const auto [least, most] = std::minmax_element(indices, indices + count);
	return { *least, *most };
}

UINT IndexSize(D3DFORMAT format)
{
	return format == D3DFMT_INDEX32 ? 4 : 2;
}

RECT WholeOf(const Surface& surface)
{
	return { 0, 0, static_cast<LONG>(surface.Width()), static_cast<LONG>(surface.Height()) };
}

bool CreateConstants(const Gpu& gpu, UINT bytes, ComRef<ID3D11Buffer>& buffer)
{
	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = (bytes + 15) / 16 * 16;
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	return SUCCEEDED(gpu.device->CreateBuffer(&desc, nullptr, buffer.Out()));
}

void WriteConstants(const Gpu& gpu, ID3D11Buffer* buffer, const void* data, UINT bytes)
{
	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (FAILED(gpu.context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return;

	std::memcpy(mapped.pData, data, bytes);
	gpu.context->Unmap(buffer, 0);
}

}

namespace Device11 {

Renderer::Renderer(const Gpu& gpu)
	: m_gpu(gpu)
	, m_painter(gpu)
	, m_states(gpu)
	, m_vertices(gpu, D3D11_BIND_VERTEX_BUFFER)
	, m_indices(gpu, D3D11_BIND_INDEX_BUFFER)
{
}

bool Renderer::Create()
{
	D3D11_BUFFER_DESC missing = {};
	missing.ByteWidth = sizeof(kMissingAttributes);
	missing.Usage = D3D11_USAGE_IMMUTABLE;
	missing.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	const D3D11_SUBRESOURCE_DATA content = { kMissingAttributes, 0, 0 };

	return m_painter.Create() && CreateConstants(m_gpu, kFloatBytes, m_vertexFloats) && CreateConstants(m_gpu, kFloatBytes, m_pixelFloats) &&
		CreateConstants(m_gpu, sizeof(FlowConstants), m_vertexFlow) && CreateConstants(m_gpu, sizeof(FlowConstants), m_pixelFlow) &&
		CreateConstants(m_gpu, sizeof(PlaceConstants), m_place) && CreateConstants(m_gpu, sizeof(RuleConstants), m_rules) &&
		SUCCEEDED(m_gpu.device->CreateBuffer(&missing, &content, m_missing.Out()));
}

void Renderer::Forget()
{
	m_painter.Forget();
	MarkDirty(Dirty_All);
}

void Renderer::SetTarget(UINT index, Surface* surface)
{
	if (m_targets[index].Set(surface))
		MarkDirty(Dirty_Targets);
}

void Renderer::SetDepth(Surface* surface)
{
	if (m_depthSurface.Set(surface))
		MarkDirty(Dirty_Targets);
}

ID3D11DepthStencilView* Renderer::DepthView()
{
	if (!m_depthSurface || !m_targets[0])
		return nullptr;

	return m_depthSurface->Pixels().Depth(m_targets[0]->Width(), m_targets[0]->Height());
}

bool Renderer::BindTargets()
{
	ID3D11RenderTargetView* views[kTargets] = {};
	ID3D11ShaderResourceView* const none[kSamplers] = {};

	for (UINT index = 0; index < kTargets; ++index)
	{
		if (m_targets[index])
			views[index] = m_targets[index]->Pixels().Target(m_targets[index]->Level());
	}

	if (views[0] == nullptr)
		return false;

	ID3D11DepthStencilView* const depth = DepthView();
	m_hasDepth = depth != nullptr;
	m_gpu.context->PSSetShaderResources(0, kSamplers, none);
	std::memset(m_views, 0, sizeof(m_views));
	m_gpu.context->OMSetRenderTargets(kTargets, views, depth);
	return true;
}

VertexProgram* Renderer::FixedVertex(const PipelineState& state)
{
	const FixedFunction::VertexKey key = FixedFunction::VertexKeyOf(state);

	for (const VertexEntry& entry : m_fixedVertices)
	{
		if (std::memcmp(&entry.key, &key, sizeof(key)) == 0)
			return entry.program.get();
	}

	m_fixedVertices.push_back({ key, std::make_unique<VertexProgram>(m_gpu, FixedFunction::VertexSource(key), true) });
	return m_fixedVertices.back().program.get();
}

PixelProgram* Renderer::FixedPixel(const PipelineState& state)
{
	const FixedFunction::PixelKey key = FixedFunction::PixelKeyOf(state);

	for (const PixelEntry& entry : m_fixedPixels)
	{
		if (std::memcmp(&entry.key, &key, sizeof(key)) == 0)
			return entry.program.get();
	}

	m_fixedPixels.push_back({ key, std::make_unique<PixelProgram>(m_gpu, FixedFunction::PixelSource(key)) });
	return m_fixedPixels.back().program.get();
}

bool Renderer::ChoosePrograms(PipelineState& state)
{
	const bool transformed = state.declaration->Find(D3DDECLUSAGE_POSITIONT, 0) != nullptr;
	const bool usesShader = state.vertexShader && !transformed;

	if (transformed != m_isTransformed)
		MarkDirty(Dirty_Place | Dirty_Rasterizer);

	m_isTransformed = transformed;
	m_vertexProgram = usesShader ? &state.vertexShader->Translated() : FixedVertex(state);
	m_pixelProgram = state.pixelShader ? &state.pixelShader->Translated() : FixedPixel(state);
	return m_vertexProgram != nullptr && m_pixelProgram != nullptr;
}

void Renderer::WarnAboutUnsupported(const PipelineState& state)
{
	if (state.render[D3DRS_FOGENABLE] != 0)
		ReportOnce("fog");

	if (state.render[D3DRS_CLIPPLANEENABLE] != 0)
		ReportOnce("user clip planes");

	if (state.render[D3DRS_SHADEMODE] == D3DSHADE_FLAT)
		ReportOnce("flat shading");

	if (state.render[D3DRS_SRGBWRITEENABLE] != 0)
		ReportOnce("sRGB writes");

	if (!state.vertexShader && !m_isTransformed && state.render[D3DRS_LIGHTING] != 0)
		ReportOnce("lights of the fixed pipeline");

	if (state.frequencies[0] != 1)
		ReportOnce("instanced geometry");
}

void Renderer::BindPrograms(PipelineState& state)
{
	VertexVariant* const variant = m_vertexProgram->For(*state.declaration.Get());
	ID3D11PixelShader* const pixel = m_pixelProgram->Shader();
	ID3D11InputLayout* const layout = variant == nullptr ? nullptr : m_vertexProgram->Layout(*variant, *state.declaration.Get());
	ID3D11VertexShader* const vertex = variant == nullptr ? nullptr : variant->shader.Get();

	if (layout != m_layout)
		m_gpu.context->IASetInputLayout(layout);

	if (vertex != m_vertexShader)
		m_gpu.context->VSSetShader(vertex, nullptr, 0);

	if (pixel != m_pixelShader)
		m_gpu.context->PSSetShader(pixel, nullptr, 0);

	m_layout = layout;
	m_vertexShader = vertex;
	m_pixelShader = pixel;

	if (m_vertexProgram->Info().floatCount > m_vertexFloatCount)
		MarkDirty(Dirty_VertexFloats);

	if (m_pixelProgram->Info().floatCount > m_pixelFloatCount)
		MarkDirty(Dirty_PixelFloats);
}

void Renderer::BindFixedState(PipelineState& state)
{
	if ((m_dirty & Dirty_Blend) != 0)
	{
		ID3D11BlendState* const blend = m_states.Blend(state);
		const DWORD factor = state.render[D3DRS_BLENDFACTOR];

		if (blend != m_blend || factor != m_blendFactor)
		{
			float colour[4] = {};
			ColourOf(factor, colour);
			m_gpu.context->OMSetBlendState(blend, colour, state.render[D3DRS_MULTISAMPLEMASK]);
		}

		m_blend = blend;
		m_blendFactor = factor;
	}

	if ((m_dirty & (Dirty_Depth | Dirty_Targets)) != 0)
		m_gpu.context->OMSetDepthStencilState(m_states.Depth(state, m_hasDepth), state.render[D3DRS_STENCILREF]);

	if ((m_dirty & (Dirty_Rasterizer | Dirty_Targets)) != 0)
	{
		const UINT bits = m_hasDepth ? DepthBits(m_depthSurface->Pixels().Shape().format) : 0;
		m_gpu.context->RSSetState(m_states.Rasterizer(state, bits, !m_isTransformed, m_targets[0]->Pixels().Samples() > 1));
	}

	if ((m_dirty & Dirty_Samplers) == 0)
		return;

	ID3D11SamplerState* samplers[kSamplers] = {};
	for (UINT slot = 0; slot < kSamplers; ++slot)
		samplers[slot] = m_states.Sampler(state.samplers[slot]);

	m_gpu.context->PSSetSamplers(0, kSamplers, samplers);
}

void Renderer::BindFloats(ID3D11Buffer* buffer, const float (*values)[4], UINT count)
{
	if (count > 0)
		WriteConstants(m_gpu, buffer, values, count * 4 * sizeof(float));
}

void Renderer::BindFlow(ID3D11Buffer* buffer, const ShaderConstants& constants)
{
	FlowConstants flow = {};
	std::memcpy(flow.integers, constants.integers, sizeof(flow.integers));
	std::memcpy(flow.booleans, constants.booleans, sizeof(flow.booleans));
	WriteConstants(m_gpu, buffer, &flow, sizeof(flow));
}

void Renderer::BindPlace(const PipelineState& state)
{
	const D3DVIEWPORT9& viewport = state.viewport;
	const float width = static_cast<float>((std::max)(viewport.Width, 1ul));
	const float height = static_cast<float>((std::max)(viewport.Height, 1ul));
	const D3D11_VIEWPORT placed = { static_cast<float>(viewport.X) + kPixelCentre, static_cast<float>(viewport.Y) + kPixelCentre, width, height,
		m_isTransformed ? 0.0f : viewport.MinZ, m_isTransformed ? 1.0f : viewport.MaxZ };

	PlaceConstants constants = {};
	constants.toClip[0] = 2.0f / width;
	constants.toClip[1] = -2.0f / height;
	constants.toClip[2] = -1.0f - 2.0f * static_cast<float>(viewport.X) / width;
	constants.toClip[3] = 1.0f + 2.0f * static_cast<float>(viewport.Y) / height;

	const D3DMATRIX& world = state.transforms[TransformIndex(D3DTS_WORLD)];
	const D3DMATRIX& view = state.transforms[TransformIndex(D3DTS_VIEW)];
	const D3DMATRIX& projection = state.transforms[TransformIndex(D3DTS_PROJECTION)];
	constants.transform = Multiply(Multiply(world, view), projection);

	WriteConstants(m_gpu, m_place.Get(), &constants, sizeof(constants));
	m_gpu.context->RSSetViewports(1, &placed);
	D3D11_RECT visible = { static_cast<LONG>(viewport.X), static_cast<LONG>(viewport.Y), static_cast<LONG>(viewport.X + viewport.Width),
		static_cast<LONG>(viewport.Y + viewport.Height) };

	if (state.render[D3DRS_SCISSORTESTENABLE] != 0)
		IntersectRect(&visible, &visible, &state.scissor);

	m_gpu.context->RSSetScissorRects(1, &visible);
}

void Renderer::BindConstants(PipelineState& state)
{
	const TranslatedShader& vertex = m_vertexProgram->Info();
	const TranslatedShader& pixel = m_pixelProgram->Info();

	if ((m_dirty & Dirty_VertexFloats) != 0)
	{
		BindFloats(m_vertexFloats.Get(), state.vertex.floats, vertex.floatCount);
		m_vertexFloatCount = vertex.floatCount;
	}

	if ((m_dirty & Dirty_PixelFloats) != 0)
	{
		BindFloats(m_pixelFloats.Get(), state.pixel.floats, (std::min)(pixel.floatCount, kPixelFloats));
		m_pixelFloatCount = pixel.floatCount;
	}

	if ((m_dirty & (Dirty_Flow | Dirty_Programs)) != 0)
	{
		if (vertex.usesIntegers)
			BindFlow(m_vertexFlow.Get(), state.vertex);

		if (pixel.usesIntegers)
			BindFlow(m_pixelFlow.Get(), state.pixel);
	}
}

void Renderer::BindTextures(PipelineState& state)
{
	const UINT used = m_pixelProgram->Info().samplers;

	for (UINT slot = 0; slot < kSamplers && used >> slot != 0; ++slot)
	{
		if ((used & 1u << slot) == 0)
			continue;

		Texture* const texture = state.textures[slot].Get();
		ID3D11ShaderResourceView* const view = texture != nullptr ? texture->Pixels().View() : nullptr;
		const uint32_t missing = MissingOf(view != nullptr ? texture : nullptr);

		if (view != m_views[slot])
			m_gpu.context->PSSetShaderResources(slot, 1, &view);

		m_views[slot] = view;

		if (missing != m_missingOnes[slot])
			MarkDirty(Dirty_Rules);

		m_missingOnes[slot] = missing;
		const SIZE nudged = m_gpu.roundsTexels ? NudgedSize(state.samplers[slot], texture) : SIZE{};

		if (nudged.cx != m_nudged[slot].cx || nudged.cy != m_nudged[slot].cy)
			MarkDirty(Dirty_Rules);

		m_nudged[slot] = nudged;
	}
}

void Renderer::BindRules(const PipelineState& state)
{
	RuleConstants rules = {};
	const bool tests = state.render[D3DRS_ALPHATESTENABLE] != 0;
	rules.alphaFunction = tests ? state.render[D3DRS_ALPHAFUNC] : static_cast<uint32_t>(D3DCMP_ALWAYS);
	rules.alphaReference = state.render[D3DRS_ALPHAREF] & 0xFF;
	ColourOf(state.render[D3DRS_TEXTUREFACTOR], rules.textureFactor);

	for (UINT slot = 0; slot < kSamplers; ++slot)
	{
		const uint32_t missing = m_missingOnes[slot];
		rules.missingOnes[slot][1] = missing >= Missing_GreenBlueAlpha ? kOneBits : 0;
		rules.missingOnes[slot][2] = missing >= Missing_BlueAlpha ? kOneBits : 0;
		rules.missingOnes[slot][3] = missing >= Missing_BlueAlpha ? kOneBits : 0;
		const SIZE nudged = m_nudged[slot];
		rules.nudges[slot][0] = nudged.cx == 0 ? 0.0f : kTexelRounding / static_cast<float>(nudged.cx);
		rules.nudges[slot][1] = nudged.cy == 0 ? 0.0f : kTexelRounding / static_cast<float>(nudged.cy);
	}

	WriteConstants(m_gpu, m_rules.Get(), &rules, sizeof(rules));
}

bool Renderer::Prepare(PipelineState& state)
{
	if (!state.declaration || !m_targets[0])
		return false;

	if (m_dirty == Dirty_All)
	{
		ID3D11Buffer* const vertex[] = { m_vertexFloats.Get(), m_vertexFlow.Get(), m_place.Get() };
		ID3D11Buffer* const pixel[] = { m_pixelFloats.Get(), m_pixelFlow.Get(), m_place.Get(), m_rules.Get() };
		ID3D11Buffer* const missing = m_missing.Get();
		const UINT zero = 0;
		m_gpu.context->VSSetConstantBuffers(0, ARRAYSIZE(vertex), vertex);
		m_gpu.context->PSSetConstantBuffers(0, ARRAYSIZE(pixel), pixel);
		m_gpu.context->IASetVertexBuffers(kMissingStream, 1, &missing, &zero, &zero);
		m_gpu.context->IASetInputLayout(nullptr);
		m_gpu.context->VSSetShader(nullptr, nullptr, 0);
		m_gpu.context->PSSetShader(nullptr, nullptr, 0);
		m_layout = nullptr;
		m_vertexShader = nullptr;
		m_pixelShader = nullptr;
		m_blend = nullptr;
		m_topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
		std::memset(m_streams, 0, sizeof(m_streams));
	}

	if ((m_dirty & Dirty_Targets) != 0 && !BindTargets())
		return false;

	if ((m_dirty & Dirty_Programs) != 0)
	{
		if (!ChoosePrograms(state))
			return false;

		WarnAboutUnsupported(state);
		BindPrograms(state);
	}

	if (m_vertexShader == nullptr || m_pixelShader == nullptr)
		return false;

	BindFixedState(state);
	BindConstants(state);

	if ((m_dirty & Dirty_Place) != 0)
		BindPlace(state);

	BindTextures(state);

	if ((m_dirty & Dirty_Rules) != 0)
		BindRules(state);

	m_dirty = 0;
	return true;
}

bool Renderer::BindStream(UINT slot, ID3D11Buffer* buffer, UINT stride, UINT offset)
{
	BoundStream& bound = m_streams[slot];

	if (bound.buffer != buffer || bound.stride != stride || bound.offset != offset)
		m_gpu.context->IASetVertexBuffers(slot, 1, &buffer, &stride, &offset);

	bound = { buffer, stride, offset };
	return true;
}

bool Renderer::BindStreams(PipelineState& state, const DrawCall& call, INT& baseVertex)
{
	const INT first = call.baseVertex + static_cast<INT>(call.firstVertex);
	baseVertex = -static_cast<INT>(call.firstVertex);

	if (call.vertexData != nullptr)
	{
		const UINT stride = call.vertexStride;
		UINT offset = 0;
		return m_vertices.Write(static_cast<const uint8_t*>(call.vertexData) + static_cast<size_t>(first) * stride,
			call.vertexCount * stride, offset) && BindStream(0, m_vertices.Buffer(), stride, offset);
	}

	if (first < 0)
		return false;

	for (UINT slot = 0; slot < kStreams; ++slot)
	{
		if ((state.declaration->Streams() & 1u << slot) == 0)
			continue;

		const Stream& stream = state.streams[slot];

		if (!stream.buffer)
			return false;

		const UINT start = stream.offset + static_cast<UINT>(first) * stream.stride;
		const UINT bytes = stream.stride == 0 ? stream.buffer->Store().Size() - stream.offset : call.vertexCount * stream.stride;
		BufferPlace place = {};

		if (!stream.buffer->Store().Place(m_vertices, start, bytes, place))
			return false;

		BindStream(slot, place.buffer, stream.stride, place.offset);
	}

	return true;
}

bool Renderer::ReadsRing(const PipelineState& state) const
{
	for (UINT slot = 0; slot < kStreams; ++slot)
	{
		const Stream& stream = state.streams[slot];

		if ((state.declaration->Streams() & 1u << slot) != 0 && stream.buffer && stream.buffer->Store().IsRewrittenOften())
			return true;
	}

	return false;
}

// Tested on Direct3D 9: vertices outside the range the caller declares are drawn all the same.
DrawCall Renderer::WithUsedVertices(const PipelineState& state, DrawCall call) const
{
	if (!call.indexed || call.vertexData != nullptr || call.indexData != nullptr || !ReadsRing(state))
		return call;

	const UINT size = IndexSize(call.indexFormat);
	const BufferStore& store = state.indices->Store();
	const UINT count = ElementCount(call.type, call.primitives);

	if ((static_cast<size_t>(call.firstIndex) + count) * size > store.Size())
		return call;

	const auto range = size == 4 ? UsedRange(reinterpret_cast<const uint32_t*>(store.Bytes()) + call.firstIndex, count)
		: UsedRange(reinterpret_cast<const uint16_t*>(store.Bytes()) + call.firstIndex, count);

	call.firstVertex = range.first;
	call.vertexCount = range.second - range.first + 1;
	return call;
}

const void* Renderer::FanIndices(const PipelineState& state, const DrawCall& call, UINT& count, D3DFORMAT& format)
{
	const uint8_t* source = static_cast<const uint8_t*>(call.indexData);

	if (call.indexed && source == nullptr)
	{
		const UINT start = call.firstIndex * IndexSize(call.indexFormat);
		const UINT needed = (call.primitives + 2) * IndexSize(call.indexFormat);

		if (start + needed > state.indices->Store().Size())
			return nullptr;

		source = state.indices->Store().Bytes() + start;
	}

	const auto at = [&](UINT position) -> uint32_t
	{
		if (!call.indexed)
			return call.firstVertex + position;

		return IndexSize(call.indexFormat) == 4 ? reinterpret_cast<const uint32_t*>(source)[position]
			: reinterpret_cast<const uint16_t*>(source)[position];
	};

	m_fan.clear();

	for (UINT triangle = 0; triangle < call.primitives; ++triangle)
	{
		m_fan.push_back(at(0));
		m_fan.push_back(at(triangle + 1));
		m_fan.push_back(at(triangle + 2));
	}

	count = call.primitives * 3;
	format = D3DFMT_INDEX32;
	return m_fan.data();
}

bool Renderer::BindIndices(PipelineState& state, const DrawCall& call, UINT count, UINT& firstIndex)
{
	const void* data = call.indexData;
	D3DFORMAT format = call.indexFormat;
	const bool fan = call.type == D3DPT_TRIANGLEFAN;

	if (fan)
		data = FanIndices(state, call, count, format);

	if (fan && data == nullptr)
		return false;

	const UINT size = IndexSize(format);
	BufferPlace place = {};

	if (data != nullptr)
	{
		if (!m_indices.Write(data, count * size, place.offset))
			return false;

		place.buffer = m_indices.Buffer();
	}
	else if (!state.indices || !state.indices->Store().Place(m_indices, call.firstIndex * size, count * size, place))
	{
		return false;
	}

	firstIndex = 0;
	m_gpu.context->IASetIndexBuffer(place.buffer, size == 4 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, place.offset);
	return true;
}

HRESULT Renderer::Draw(PipelineState& state, const DrawCall& asked)
{
	if (asked.primitives == 0)
		return D3D_OK;

	if (asked.indexed && asked.indexData == nullptr && !state.indices)
		return D3DERR_INVALIDCALL;

	if (!Prepare(state))
		return D3DERR_INVALIDCALL;

	const DrawCall call = WithUsedVertices(state, asked);
	INT baseVertex = 0;

	if (!BindStreams(state, call, baseVertex))
		return D3DERR_INVALIDCALL;

	const D3D11_PRIMITIVE_TOPOLOGY topology = Topology(call.type);

	if (topology != m_topology)
		m_gpu.context->IASetPrimitiveTopology(topology);

	m_topology = topology;
	const bool fan = call.type == D3DPT_TRIANGLEFAN;
	const UINT count = fan ? call.primitives * 3 : ElementCount(call.type, call.primitives);

	for (const Bound<Surface>& target : m_targets)
	{
		if (target)
			target->Pixels().NoteDrawnInto();
	}

	if (!call.indexed && !fan)
	{
		m_gpu.context->Draw(count, 0);
		return D3D_OK;
	}

	UINT firstIndex = 0;

	if (!BindIndices(state, call, count, firstIndex))
		return D3DERR_INVALIDCALL;

	m_gpu.context->DrawIndexed(count, firstIndex, baseVertex);
	return D3D_OK;
}

void Renderer::ClearTargets(const RECT* areas, UINT count, bool whole, D3DCOLOR colour)
{
	float values[4] = {};
	ColourOf(colour, values);

	for (const Bound<Surface>& target : m_targets)
	{
		ID3D11RenderTargetView* const view = target ? target->Pixels().Target(target->Level()) : nullptr;

		if (view == nullptr)
			continue;

		target->Pixels().NoteDrawnInto();

		if (whole)
			m_gpu.context->ClearRenderTargetView(view, values);
		else
			m_gpu.context->ClearView(view, values, areas, count);
	}
}

void Renderer::ClearDepth(const RECT* areas, UINT count, bool whole, UINT flags, float depth, UINT8 stencil)
{
	ID3D11DepthStencilView* const view = DepthView();

	if (view == nullptr)
		return;

	if (whole)
	{
		m_gpu.context->ClearDepthStencilView(view, flags, depth, stencil);
		return;
	}

	for (UINT index = 0; index < count; ++index)
		m_painter.ClearDepth(view, areas[index], flags, depth, stencil);

	MarkDirty(Dirty_All);
}

HRESULT Renderer::Clear(const PipelineState& state, DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR colour, float depth, DWORD stencil)
{
	if (!m_targets[0] || (count > 0 && rects == nullptr))
		return D3DERR_INVALIDCALL;

	const RECT all = WholeOf(*m_targets[0].Get());
	const D3DVIEWPORT9& viewport = state.viewport;
	const RECT seen = { static_cast<LONG>(viewport.X), static_cast<LONG>(viewport.Y), static_cast<LONG>(viewport.X + viewport.Width),
		static_cast<LONG>(viewport.Y + viewport.Height) };
	RECT limit = {};
	IntersectRect(&limit, &all, &seen);

	if (state.render[D3DRS_SCISSORTESTENABLE] != 0)
		IntersectRect(&limit, &limit, &state.scissor);

	RECT areas[kMostAreas] = { limit };
	UINT areaCount = IsRectEmpty(&limit) ? 0 : 1;
	DWORD taken = 0;

	do
	{
		if (count > 0)
			areaCount = 0;

		for (; taken < count && areaCount < kMostAreas; ++taken)
		{
			const RECT asked = { rects[taken].x1, rects[taken].y1, rects[taken].x2, rects[taken].y2 };

			if (IntersectRect(&areas[areaCount], &asked, &limit))
				++areaCount;
		}

		if (areaCount == 0)
			continue;

		const bool whole = areaCount == 1 && EqualRect(&areas[0], &all);

		if ((flags & D3DCLEAR_TARGET) != 0)
			ClearTargets(areas, areaCount, whole, colour);

		const UINT depthFlags = ((flags & D3DCLEAR_ZBUFFER) != 0 ? D3D11_CLEAR_DEPTH : 0u) |
			((flags & D3DCLEAR_STENCIL) != 0 ? D3D11_CLEAR_STENCIL : 0u);

		if (depthFlags != 0)
			ClearDepth(areas, areaCount, whole, depthFlags, depth, static_cast<UINT8>(stencil));
	}
	while (taken < count);

	return D3D_OK;
}

HRESULT Renderer::Stretch(Surface& source, const RECT* from, Surface& target, const RECT* to, D3DTEXTUREFILTERTYPE filter)
{
	const RECT sourceArea = from != nullptr ? *from : WholeOf(source);
	const RECT targetArea = to != nullptr ? *to : WholeOf(target);
	const HRESULT result = m_painter.Copy(source.Pixels(), source.Level(), sourceArea, target.Pixels(), target.Level(), targetArea,
		filter == D3DTEXF_LINEAR);
	MarkDirty(Dirty_All);
	return result;
}

HRESULT Renderer::Fill(Surface& target, const RECT* rect, D3DCOLOR colour)
{
	ID3D11RenderTargetView* const view = target.Pixels().Target(target.Level());

	if (view == nullptr)
		return D3DERR_INVALIDCALL;

	float values[4] = {};
	ColourOf(colour, values);
	const RECT area = rect != nullptr ? *rect : WholeOf(target);
	target.Pixels().NoteDrawnInto();
	m_gpu.context->ClearView(view, values, &area, 1);
	return D3D_OK;
}

bool Renderer::ShowOn(Image& picture, ID3D11Texture2D* target, ID3D11RenderTargetView* view, UINT width, UINT height)
{
	const bool shown = m_painter.CopyTo(picture, target, view, width, height);
	MarkDirty(Dirty_All);
	return shown;
}

}
