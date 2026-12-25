#pragma once

#include "D3D9/Direct3D12/RendererChoice.h"

#include <Windows.h>

namespace WrapperRuntime
{
	HMODULE Load();

	void UseDxvk(bool on);
	void UseDgVoodoo(bool on);
	void UseRenderer(RendererChoice::Renderer renderer);
}
