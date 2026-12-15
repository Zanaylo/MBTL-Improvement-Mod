#include "D3D9/Direct3D12/RendererChoice.h"

#include <cctype>

const char* const RendererChoice::kDirect3D9 = "d3d9";
const char* const RendererChoice::kDirect3D12 = "d3d12";

bool RendererChoice::IsDirect3D12(const std::string& saved)
{
	std::string normalised;

	for (const char letter : saved)
	{
		if (!isspace(static_cast<unsigned char>(letter)))
			normalised += static_cast<char>(tolower(static_cast<unsigned char>(letter)));
	}

	return normalised == kDirect3D12;
}
