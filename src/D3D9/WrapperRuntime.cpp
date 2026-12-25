#include "D3D9/WrapperRuntime.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "D3D9/DgVoodoo.h"
#include "D3D9/Dxvk.h"

namespace {

HMODULE Usable(HMODULE module, const char* name)
{
	if (module == nullptr || GetProcAddress(module, "Direct3DCreate9") != nullptr)
		return module;

	LOG("%s has no Direct3DCreate9, so it is not used", name);
	return nullptr;
}

void SaveRenderer(RendererChoice::Renderer renderer)
{
	g_settings.renderer = RendererChoice::SavedName(renderer);
	Settings::SaveString("Video", "Renderer", g_settings.renderer.c_str());
}

}

HMODULE WrapperRuntime::Load()
{
	if (HMODULE const module = Usable(DgVoodoo::Load(), "dgVoodoo's D3D9.dll"))
		return module;

	return Usable(Dxvk::Load(), "DXVK's d3d9.dll");
}

void WrapperRuntime::UseDxvk(bool on)
{
	Dxvk::SetEnabled(on);

	if (!on)
		return;

	DgVoodoo::SetEnabled(false);
	SaveRenderer(RendererChoice::Renderer::Direct3D9);
}

void WrapperRuntime::UseDgVoodoo(bool on)
{
	DgVoodoo::SetEnabled(on);

	if (!on)
		return;

	Dxvk::SetEnabled(false);
	SaveRenderer(RendererChoice::Renderer::Direct3D9);
}

void WrapperRuntime::UseRenderer(RendererChoice::Renderer renderer)
{
	SaveRenderer(renderer);

	if (renderer == RendererChoice::Renderer::Direct3D9)
		return;

	Dxvk::SetEnabled(false);
	DgVoodoo::SetEnabled(false);
}
