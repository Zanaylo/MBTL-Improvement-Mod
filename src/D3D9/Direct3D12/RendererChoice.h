#pragma once

#include <string>

namespace RendererChoice
{
	extern const char* const kDirect3D9;
	extern const char* const kDirect3D12;

	bool IsDirect3D12(const std::string& saved);
}
