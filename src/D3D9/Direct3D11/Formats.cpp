#include "D3D9/Direct3D11/Formats.h"

namespace {

using Device11::Expansion;
using Device11::FormatInfo;

constexpr uint32_t kOpaque = 0xFF000000u;
constexpr UINT kNonMaskableSamples = 4;

constexpr FormatInfo kFormats[] = {
	{ D3DFMT_A8R8G8B8, DXGI_FORMAT_B8G8R8A8_UNORM, 4, 1, Expansion::None, false },
	{ D3DFMT_X8R8G8B8, DXGI_FORMAT_B8G8R8X8_UNORM, 4, 1, Expansion::None, false },
	{ D3DFMT_A8B8G8R8, DXGI_FORMAT_R8G8B8A8_UNORM, 4, 1, Expansion::None, false },
	{ D3DFMT_A2B10G10R10, DXGI_FORMAT_R10G10B10A2_UNORM, 4, 1, Expansion::None, false },
	{ D3DFMT_R8G8B8, DXGI_FORMAT_B8G8R8A8_UNORM, 3, 1, Expansion::Rgb24, false },
	{ D3DFMT_R5G6B5, DXGI_FORMAT_B5G6R5_UNORM, 2, 1, Expansion::None, false },
	{ D3DFMT_A1R5G5B5, DXGI_FORMAT_B5G5R5A1_UNORM, 2, 1, Expansion::None, false },
	{ D3DFMT_X1R5G5B5, DXGI_FORMAT_B8G8R8A8_UNORM, 2, 1, Expansion::Rgb555, false },
	{ D3DFMT_A4R4G4B4, DXGI_FORMAT_B4G4R4A4_UNORM, 2, 1, Expansion::None, false },
	{ D3DFMT_X4R4G4B4, DXGI_FORMAT_B8G8R8A8_UNORM, 2, 1, Expansion::Rgb444, false },
	{ D3DFMT_A8, DXGI_FORMAT_A8_UNORM, 1, 1, Expansion::None, false },
	{ D3DFMT_L8, DXGI_FORMAT_B8G8R8A8_UNORM, 1, 1, Expansion::Luminance, false },
	{ D3DFMT_A8L8, DXGI_FORMAT_B8G8R8A8_UNORM, 2, 1, Expansion::AlphaLuminance, false },
	{ D3DFMT_A16B16G16R16, DXGI_FORMAT_R16G16B16A16_UNORM, 8, 1, Expansion::None, false },
	{ D3DFMT_A16B16G16R16F, DXGI_FORMAT_R16G16B16A16_FLOAT, 8, 1, Expansion::None, false },
	{ D3DFMT_A32B32G32R32F, DXGI_FORMAT_R32G32B32A32_FLOAT, 16, 1, Expansion::None, false },
	{ D3DFMT_G16R16, DXGI_FORMAT_R16G16_UNORM, 4, 1, Expansion::None, false },
	{ D3DFMT_G16R16F, DXGI_FORMAT_R16G16_FLOAT, 4, 1, Expansion::None, false },
	{ D3DFMT_G32R32F, DXGI_FORMAT_R32G32_FLOAT, 8, 1, Expansion::None, false },
	{ D3DFMT_R16F, DXGI_FORMAT_R16_FLOAT, 2, 1, Expansion::None, false },
	{ D3DFMT_R32F, DXGI_FORMAT_R32_FLOAT, 4, 1, Expansion::None, false },
	{ D3DFMT_DXT1, DXGI_FORMAT_BC1_UNORM, 8, 4, Expansion::None, false },
	{ D3DFMT_DXT2, DXGI_FORMAT_BC2_UNORM, 16, 4, Expansion::None, false },
	{ D3DFMT_DXT3, DXGI_FORMAT_BC2_UNORM, 16, 4, Expansion::None, false },
	{ D3DFMT_DXT4, DXGI_FORMAT_BC3_UNORM, 16, 4, Expansion::None, false },
	{ D3DFMT_DXT5, DXGI_FORMAT_BC3_UNORM, 16, 4, Expansion::None, false },
	{ D3DFMT_D16, DXGI_FORMAT_D16_UNORM, 2, 1, Expansion::None, true },
	{ D3DFMT_D16_LOCKABLE, DXGI_FORMAT_D16_UNORM, 2, 1, Expansion::None, true },
	{ D3DFMT_D24S8, DXGI_FORMAT_D24_UNORM_S8_UINT, 4, 1, Expansion::None, true },
	{ D3DFMT_D24X8, DXGI_FORMAT_D24_UNORM_S8_UINT, 4, 1, Expansion::None, true },
	{ D3DFMT_D32, DXGI_FORMAT_D32_FLOAT, 4, 1, Expansion::None, true },
};

uint32_t Grey(uint32_t level)
{
	return level | level << 8 | level << 16;
}

uint32_t FromFiveBits(uint32_t value)
{
	return value << 3 | value >> 2;
}

uint32_t From555(uint32_t pixel)
{
	return kOpaque | FromFiveBits(pixel >> 10 & 31) << 16 | FromFiveBits(pixel >> 5 & 31) << 8 | FromFiveBits(pixel & 31);
}

uint32_t From444(uint32_t pixel)
{
	constexpr uint32_t kRepeatNibble = 17;
	return kOpaque | (pixel >> 8 & 15) * kRepeatNibble << 16 | (pixel >> 4 & 15) * kRepeatNibble << 8 |
		(pixel & 15) * kRepeatNibble;
}

uint32_t Word(const uint8_t* source, UINT index)
{
	return source[index * 2] | source[index * 2 + 1] << 8;
}

}

const FormatInfo* Device11::FindFormat(D3DFORMAT format)
{
	for (const FormatInfo& info : kFormats)
	{
		if (info.format == format)
			return &info;
	}

	return nullptr;
}

UINT Device11::RowBytes(const FormatInfo& info, UINT width)
{
	return (width + info.blockSize - 1) / info.blockSize * info.unitBytes;
}

UINT Device11::RowCount(const FormatInfo& info, UINT height)
{
	return (height + info.blockSize - 1) / info.blockSize;
}

void Device11::ExpandRow(Expansion expansion, const uint8_t* source, uint32_t* destination, UINT width)
{
	for (UINT x = 0; x < width; ++x)
	{
		switch (expansion)
		{
		case Expansion::Luminance:
			destination[x] = kOpaque | Grey(source[x]);
			break;
		case Expansion::AlphaLuminance:
			destination[x] = static_cast<uint32_t>(source[x * 2 + 1]) << 24 | Grey(source[x * 2]);
			break;
		case Expansion::Rgb24:
			destination[x] = kOpaque | source[x * 3 + 2] << 16 | source[x * 3 + 1] << 8 | source[x * 3];
			break;
		case Expansion::Rgb555:
			destination[x] = From555(Word(source, x));
			break;
		case Expansion::Rgb444:
			destination[x] = From444(Word(source, x));
			break;
		default:
			return;
		}
	}
}

UINT Device11::SampleCount(D3DMULTISAMPLE_TYPE type, DWORD)
{
	if (type == D3DMULTISAMPLE_NONE)
		return 1;

	return type == D3DMULTISAMPLE_NONMASKABLE ? kNonMaskableSamples : static_cast<UINT>(type);
}

UINT Device11::DepthBits(D3DFORMAT format)
{
	return format == D3DFMT_D16 || format == D3DFMT_D16_LOCKABLE ? 16 : 24;
}
