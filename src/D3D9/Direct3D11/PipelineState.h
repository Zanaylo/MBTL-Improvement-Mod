#pragma once

#include "D3D9/Direct3D11/BitSet.h"
#include "D3D9/Direct3D11/Programs.h"
#include "D3D9/Direct3D11/Resources.h"

#include <d3d9.h>

namespace Device11
{
	constexpr UINT kRenderStates = 256;
	constexpr UINT kSamplers = 16;
	constexpr UINT kSamplerStates = 16;
	constexpr UINT kStages = 8;
	constexpr UINT kStageStates = 40;
	constexpr UINT kStreams = 16;
	constexpr UINT kFlowConstants = 16;
	constexpr UINT kTransforms = 11;

	struct Stream
	{
		Bound<VertexBuffer> buffer;
		UINT offset = 0;
		UINT stride = 0;
	};

	struct ShaderConstants
	{
		float floats[kVertexFloats][4] = {};
		int integers[kFlowConstants][4] = {};
		int booleans[kFlowConstants] = {};
	};

	enum class Single : unsigned
	{
		VertexShader,
		PixelShader,
		Declaration,
		Indices,
		Viewport,
		Scissor,
		Material,
		Count,
	};

	struct PipelineState
	{
		PipelineState();

		DWORD render[kRenderStates] = {};
		DWORD samplers[kSamplers][kSamplerStates] = {};
		DWORD stages[kStages][kStageStates] = {};
		Bound<Texture> textures[kSamplers];
		Stream streams[kStreams];
		UINT frequencies[kStreams] = {};
		ShaderConstants vertex;
		ShaderConstants pixel;
		D3DMATRIX transforms[kTransforms] = {};
		Bound<VertexShader> vertexShader;
		Bound<PixelShader> pixelShader;
		Bound<Declaration> declaration;
		Bound<IndexBuffer> indices;
		D3DVIEWPORT9 viewport = {};
		RECT scissor = {};
		D3DMATERIAL9 material = {};
	};

	struct ConstantMask
	{
		BitSet<kVertexFloats> floats;
		BitSet<kFlowConstants> integers;
		BitSet<kFlowConstants> booleans;

		void SetAll();
	};

	struct StateMask
	{
		BitSet<kRenderStates> render;
		BitSet<kSamplers * kSamplerStates> samplers;
		BitSet<kStages * kStageStates> stages;
		BitSet<kSamplers> textures;
		BitSet<kStreams> streams;
		BitSet<kStreams> frequencies;
		ConstantMask vertex;
		ConstantMask pixel;
		BitSet<kTransforms> transforms;
		BitSet<static_cast<unsigned>(Single::Count)> singles;

		void Mark(Single single) { singles.Set(static_cast<unsigned>(single)); }
		static StateMask Of(D3DSTATEBLOCKTYPE type);
	};

	int TransformIndex(D3DTRANSFORMSTATETYPE state);
	void CopyState(const StateMask& mask, const PipelineState& from, PipelineState& to);
}
