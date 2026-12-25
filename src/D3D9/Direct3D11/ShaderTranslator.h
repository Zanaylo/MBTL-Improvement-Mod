#pragma once

#include <Windows.h>
#include <d3d9.h>

#include <cstddef>
#include <string>
#include <vector>

namespace Device11
{
	constexpr int kInterpolators = 16;
	constexpr UINT kVertexFloats = 256;
	constexpr UINT kPixelFloats = 224;

	struct ShaderInput
	{
		UINT slot;
		UINT usage;
		UINT usageIndex;
	};

	struct TranslatedShader
	{
		std::string source;
		std::string error;
		std::vector<ShaderInput> inputs;
		UINT samplers = 0;
		UINT floatCount = 0;
		bool usesIntegers = false;
	};

	size_t ShaderTokenCount(const DWORD* tokens);
	int InterpolatorSlot(UINT usage, UINT usageIndex);
	UINT AttributeIndex(UINT usage, UINT usageIndex);
	TranslatedShader TranslateShader(const DWORD* tokens, size_t count);

	const char* SharedDeclarations();
	const char* PixelRules();
}
