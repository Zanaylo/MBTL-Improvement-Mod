#include "D3D9/Direct3D11/ShaderCompiler.h"

#include "Core/X87Precision.h"
#include "Core/logger.h"
#include "Core/utils.h"

#include <Windows.h>
#include <d3dcompiler.h>

namespace {

constexpr UINT kFlags = D3DCOMPILE_OPTIMIZATION_LEVEL1 | D3DCOMPILE_IEEE_STRICTNESS;
constexpr int kMostLoggedCharacters = 600;

pD3DCompile Compiler()
{
	static const pD3DCompile compile = []
	{
		const HMODULE module = LoadLibraryA((GetSystemDirectoryPath() + "d3dcompiler_47.dll").c_str());
		return module == nullptr ? nullptr : reinterpret_cast<pD3DCompile>(GetProcAddress(module, "D3DCompile"));
	}();

	return compile;
}

}

bool Device11::LoadShaderCompiler()
{
	return Compiler() != nullptr;
}

bool Device11::CompileShader(const std::string& source, const char* profile, const D3D_SHADER_MACRO* macros, ComRef<ID3DBlob>& code)
{
	if (Compiler() == nullptr || source.empty())
		return false;

	const FullX87Precision precision;
	ComRef<ID3DBlob> messages;
	const HRESULT result = Compiler()(source.data(), source.size(), nullptr, macros, nullptr, "main", profile, kFlags, 0, code.Out(),
		messages.Out());

	if (SUCCEEDED(result))
		return true;

	LOG("[Direct3D11] a %s shader did not compile (0x%08lx): %.*s", profile, static_cast<unsigned long>(result), kMostLoggedCharacters,
		messages ? static_cast<const char*>(messages->GetBufferPointer()) : "no message");
	return false;
}
