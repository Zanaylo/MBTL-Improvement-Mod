#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/Gpu.h"
#include "D3D9/Direct3D11/Image.h"

#include <vector>

namespace Device11
{
	// Whole-rectangle work that Direct3D 9 does in one call: scaled copies and clears of part of a depth buffer.
	class Painter
	{
	public:
		explicit Painter(const Gpu& gpu) : m_gpu(gpu) {}

		bool Create();
		HRESULT Copy(Image& source, UINT sourceLevel, const RECT& from, Image& target, UINT targetLevel, const RECT& to, bool smooth);
		bool CopyTo(Image& source, ID3D11Texture2D* target, ID3D11RenderTargetView* targetView, UINT width, UINT height);
		void ClearDepth(ID3D11DepthStencilView* view, const RECT& area, UINT flags, float depth, UINT8 stencil);
		void Forget() { m_resolved.clear(); }

	private:
		struct Resolved
		{
			DXGI_FORMAT format;
			UINT width;
			UINT height;
			ComRef<ID3D11Texture2D> texture;
			ComRef<ID3D11ShaderResourceView> view;
		};

		Resolved* Resolve(Image& source);
		ID3D11DepthStencilState* DepthWriter(UINT flags);
		void Draw(ID3D11ShaderResourceView* view, UINT width, UINT height, const RECT& from, ID3D11RenderTargetView* target,
			const RECT& to, bool smooth);
		void SetPlace(const RECT& to);

		Gpu m_gpu;
		std::vector<Resolved> m_resolved;
		ComRef<ID3D11VertexShader> m_vertex;
		ComRef<ID3D11PixelShader> m_copy;
		ComRef<ID3D11Buffer> m_constants;
		ComRef<ID3D11SamplerState> m_point;
		ComRef<ID3D11SamplerState> m_linear;
		ComRef<ID3D11RasterizerState> m_rasterizer;
		ComRef<ID3D11DepthStencilState> m_noDepth;
		ComRef<ID3D11DepthStencilState> m_depthWriters[4];
	};
}
