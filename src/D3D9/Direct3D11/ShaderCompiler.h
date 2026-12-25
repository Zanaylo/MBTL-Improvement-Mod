#pragma once

#include "Core/ComRef.h"

#include <d3dcommon.h>

#include <string>

struct _D3D_SHADER_MACRO;

namespace Device11
{
	bool LoadShaderCompiler();
	bool CompileShader(const std::string& source, const char* profile, const _D3D_SHADER_MACRO* macros, ComRef<ID3DBlob>& code);
}
