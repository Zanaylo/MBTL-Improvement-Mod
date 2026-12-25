#pragma once

#include <d3d11_4.h>
#include <dxgi1_5.h>

namespace Device11
{
	struct Gpu
	{
		ID3D11Device* device = nullptr;
		ID3D11DeviceContext1* context = nullptr;
		IDXGIFactory2* factory = nullptr;
		bool tearing = false;
		bool roundsTexels = false;
	};
}
