#include "D3D9/Direct3D12/RendererChoice.h"

#include <cctype>

namespace {

constexpr const char* kSavedNames[] = { "d3d9", "d3d11", "d3d12" };

std::string Normalised(const std::string& saved)
{
	std::string normalised;

	for (const char letter : saved)
	{
		if (!isspace(static_cast<unsigned char>(letter)))
			normalised += static_cast<char>(tolower(static_cast<unsigned char>(letter)));
	}

	return normalised;
}

}

RendererChoice::Renderer RendererChoice::Parse(const std::string& saved)
{
	const std::string name = Normalised(saved);

	for (const Renderer renderer : { Renderer::Direct3D11, Renderer::Direct3D12 })
	{
		if (name == SavedName(renderer))
			return renderer;
	}

	return Renderer::Direct3D9;
}

const char* RendererChoice::SavedName(Renderer renderer)
{
	return kSavedNames[static_cast<int>(renderer)];
}
