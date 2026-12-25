#pragma once

#include <Windows.h>
#include <d3d9.h>
#include <dxgiformat.h>

#include <cstdint>

namespace Device11
{
	enum class Expansion
	{
		None,
		Luminance,
		AlphaLuminance,
		Rgb24,
		Rgb555,
		Rgb444,
	};

	struct FormatInfo
	{
		D3DFORMAT format;
		DXGI_FORMAT texture;
		UINT unitBytes;
		UINT blockSize;
		Expansion expansion;
		bool isDepth;
	};

	const FormatInfo* FindFormat(D3DFORMAT format);
	UINT RowBytes(const FormatInfo& info, UINT width);
	UINT RowCount(const FormatInfo& info, UINT height);
	void ExpandRow(Expansion expansion, const uint8_t* source, uint32_t* destination, UINT width);
	UINT SampleCount(D3DMULTISAMPLE_TYPE type, DWORD quality);
	UINT DepthBits(D3DFORMAT format);
}
