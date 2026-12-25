#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/PipelineState.h"
#include "D3D9/Direct3D11/FixedFunction.h"
#include "D3D9/Direct3D11/GeometryRing.h"
#include "D3D9/Direct3D11/Painter.h"
#include "D3D9/Direct3D11/StateCache.h"

#include <memory>
#include <vector>

namespace Device11
{
	constexpr UINT kTargets = 4;

	enum Dirty : uint32_t
	{
		Dirty_Programs = 1 << 0,
		Dirty_Blend = 1 << 1,
		Dirty_Depth = 1 << 2,
		Dirty_Rasterizer = 1 << 3,
		Dirty_Samplers = 1 << 4,
		Dirty_VertexFloats = 1 << 5,
		Dirty_PixelFloats = 1 << 6,
		Dirty_Flow = 1 << 7,
		Dirty_Place = 1 << 8,
		Dirty_Rules = 1 << 9,
		Dirty_Targets = 1 << 10,
		Dirty_All = 0xFFFFFFFF,
	};

	struct DrawCall
	{
		D3DPRIMITIVETYPE type;
		UINT primitives;
		INT baseVertex;
		UINT firstVertex;
		UINT vertexCount;
		UINT firstIndex;
		const void* indexData;
		const void* vertexData;
		UINT vertexStride;
		D3DFORMAT indexFormat;
		bool indexed;
	};

	class Renderer
	{
	public:
		explicit Renderer(const Gpu& gpu);

		bool Create();
		void MarkDirty(uint32_t what) { m_dirty |= what; }

		void SetTarget(UINT index, Surface* surface);
		void SetDepth(Surface* surface);
		Surface* Target(UINT index) const { return m_targets[index].Get(); }
		Surface* Depth() const { return m_depthSurface.Get(); }

		HRESULT Draw(PipelineState& state, const DrawCall& call);
		HRESULT Clear(const PipelineState& state, DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR colour, float depth, DWORD stencil);
		HRESULT Stretch(Surface& source, const RECT* from, Surface& target, const RECT* to, D3DTEXTUREFILTERTYPE filter);
		HRESULT Fill(Surface& target, const RECT* rect, D3DCOLOR colour);
		bool ShowOn(Image& picture, ID3D11Texture2D* target, ID3D11RenderTargetView* view, UINT width, UINT height);
		void Forget();

	private:
		struct VertexEntry
		{
			FixedFunction::VertexKey key;
			std::unique_ptr<VertexProgram> program;
		};

		struct PixelEntry
		{
			FixedFunction::PixelKey key;
			std::unique_ptr<PixelProgram> program;
		};

		VertexProgram* FixedVertex(const PipelineState& state);
		PixelProgram* FixedPixel(const PipelineState& state);
		bool ChoosePrograms(PipelineState& state);
		bool Prepare(PipelineState& state);
		bool BindTargets();
		void BindPrograms(PipelineState& state);
		void BindFixedState(PipelineState& state);
		void BindConstants(PipelineState& state);
		void BindFloats(ID3D11Buffer* buffer, const float (*values)[4], UINT count);
		void BindFlow(ID3D11Buffer* buffer, const ShaderConstants& constants);
		void BindPlace(const PipelineState& state);
		void BindTextures(PipelineState& state);
		void BindRules(const PipelineState& state);
		bool BindStreams(PipelineState& state, const DrawCall& call, INT& baseVertex);
		bool BindStream(UINT slot, ID3D11Buffer* buffer, UINT stride, UINT offset);
		bool ReadsRing(const PipelineState& state) const;
		DrawCall WithUsedVertices(const PipelineState& state, DrawCall call) const;
		bool BindIndices(PipelineState& state, const DrawCall& call, UINT count, UINT& firstIndex);
		const void* FanIndices(const PipelineState& state, const DrawCall& call, UINT& count, D3DFORMAT& format);
		ID3D11DepthStencilView* DepthView();
		void WarnAboutUnsupported(const PipelineState& state);
		void ClearTargets(const RECT* areas, UINT count, bool whole, D3DCOLOR colour);
		void ClearDepth(const RECT* areas, UINT count, bool whole, UINT flags, float depth, UINT8 stencil);

		Gpu m_gpu;
		Painter m_painter;
		StateCache m_states;
		GeometryRing m_vertices;
		GeometryRing m_indices;
		uint32_t m_dirty = Dirty_All;

		Bound<Surface> m_targets[kTargets];
		Bound<Surface> m_depthSurface;
		bool m_hasDepth = false;

		std::vector<VertexEntry> m_fixedVertices;
		std::vector<PixelEntry> m_fixedPixels;
		VertexProgram* m_vertexProgram = nullptr;
		PixelProgram* m_pixelProgram = nullptr;
		bool m_isTransformed = false;

		ComRef<ID3D11Buffer> m_vertexFloats;
		ComRef<ID3D11Buffer> m_pixelFloats;
		ComRef<ID3D11Buffer> m_vertexFlow;
		ComRef<ID3D11Buffer> m_pixelFlow;
		ComRef<ID3D11Buffer> m_place;
		ComRef<ID3D11Buffer> m_rules;
		ComRef<ID3D11Buffer> m_missing;

		UINT m_vertexFloatCount = 0;
		UINT m_pixelFloatCount = 0;
		uint32_t m_missingOnes[kSamplers] = {};
		SIZE m_nudged[kSamplers] = {};
		ID3D11ShaderResourceView* m_views[kSamplers] = {};
		ID3D11InputLayout* m_layout = nullptr;
		ID3D11VertexShader* m_vertexShader = nullptr;
		ID3D11PixelShader* m_pixelShader = nullptr;
		ID3D11BlendState* m_blend = nullptr;
		DWORD m_blendFactor = 0;
		D3D11_PRIMITIVE_TOPOLOGY m_topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;

		struct BoundStream
		{
			ID3D11Buffer* buffer;
			UINT stride;
			UINT offset;
		};

		BoundStream m_streams[kStreams] = {};
		std::vector<uint32_t> m_fan;
	};
}
