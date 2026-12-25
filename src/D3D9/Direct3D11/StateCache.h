#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/PipelineState.h"
#include "D3D9/Direct3D11/Gpu.h"

#include <cstring>
#include <memory>
#include <vector>

namespace Device11
{
	template <typename Desc, typename Object>
	class DescCache
	{
	public:
		template <typename Create>
		Object* Get(const Desc& desc, Create create)
		{
			for (const auto& entry : m_entries)
			{
				if (std::memcmp(&entry->desc, &desc, sizeof(desc)) == 0)
					return entry->object.Get();
			}

			m_entries.push_back(std::make_unique<Entry>());
			std::memcpy(&m_entries.back()->desc, &desc, sizeof(desc));
			create(m_entries.back()->object.Out());
			return m_entries.back()->object.Get();
		}

	private:
		struct Entry
		{
			Desc desc;
			ComRef<Object> object;
		};

		std::vector<std::unique_ptr<Entry>> m_entries;
	};

	class StateCache
	{
	public:
		explicit StateCache(const Gpu& gpu) : m_gpu(gpu) {}

		ID3D11BlendState* Blend(const PipelineState& state);
		ID3D11DepthStencilState* Depth(const PipelineState& state, bool hasDepth);
		ID3D11RasterizerState* Rasterizer(const PipelineState& state, UINT depthBits, bool clipsDepth, bool multisampled);
		ID3D11SamplerState* Sampler(const DWORD* states);

	private:
		Gpu m_gpu;
		DescCache<D3D11_BLEND_DESC, ID3D11BlendState> m_blend;
		DescCache<D3D11_DEPTH_STENCIL_DESC, ID3D11DepthStencilState> m_depth;
		DescCache<D3D11_RASTERIZER_DESC, ID3D11RasterizerState> m_rasterizer;
		DescCache<D3D11_SAMPLER_DESC, ID3D11SamplerState> m_sampler;
	};

	float FloatOf(DWORD bits);
	void ColourOf(D3DCOLOR colour, float (&out)[4]);
}
