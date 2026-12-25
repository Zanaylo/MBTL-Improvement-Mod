#pragma once

#include <string>

namespace RendererChoice
{
	enum class Renderer
	{
		Direct3D9,
		Direct3D11,
		Direct3D12,
	};

	Renderer Parse(const std::string& saved);
	const char* SavedName(Renderer renderer);
}
