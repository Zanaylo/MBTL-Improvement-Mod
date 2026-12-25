#include "D3D9/Direct3D11/Programs.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/Direct3D11/ShaderCompiler.h"

#include <d3dcompiler.h>

#include <cstring>

namespace {

constexpr D3DVERTEXELEMENT9 kEnd = D3DDECL_END();
constexpr UINT kInputKindBits = 2;

enum InputKind : uint32_t
{
	Input_Float = 0,
	Input_Unsigned = 1,
	Input_Signed = 2,
};

struct ElementFormat
{
	DXGI_FORMAT format;
	InputKind kind;
};

ElementFormat FormatOf(BYTE type)
{
	switch (type)
	{
	case D3DDECLTYPE_FLOAT1: return { DXGI_FORMAT_R32_FLOAT, Input_Float };
	case D3DDECLTYPE_FLOAT2: return { DXGI_FORMAT_R32G32_FLOAT, Input_Float };
	case D3DDECLTYPE_FLOAT3: return { DXGI_FORMAT_R32G32B32_FLOAT, Input_Float };
	case D3DDECLTYPE_FLOAT4: return { DXGI_FORMAT_R32G32B32A32_FLOAT, Input_Float };
	case D3DDECLTYPE_D3DCOLOR: return { DXGI_FORMAT_B8G8R8A8_UNORM, Input_Float };
	case D3DDECLTYPE_UBYTE4: return { DXGI_FORMAT_R8G8B8A8_UINT, Input_Unsigned };
	case D3DDECLTYPE_SHORT2: return { DXGI_FORMAT_R16G16_SINT, Input_Signed };
	case D3DDECLTYPE_SHORT4: return { DXGI_FORMAT_R16G16B16A16_SINT, Input_Signed };
	case D3DDECLTYPE_UBYTE4N: return { DXGI_FORMAT_R8G8B8A8_UNORM, Input_Float };
	case D3DDECLTYPE_SHORT2N: return { DXGI_FORMAT_R16G16_SNORM, Input_Float };
	case D3DDECLTYPE_SHORT4N: return { DXGI_FORMAT_R16G16B16A16_SNORM, Input_Float };
	case D3DDECLTYPE_USHORT2N: return { DXGI_FORMAT_R16G16_UNORM, Input_Float };
	case D3DDECLTYPE_USHORT4N: return { DXGI_FORMAT_R16G16B16A16_UNORM, Input_Float };
	case D3DDECLTYPE_FLOAT16_2: return { DXGI_FORMAT_R16G16_FLOAT, Input_Float };
	case D3DDECLTYPE_FLOAT16_4: return { DXGI_FORMAT_R16G16B16A16_FLOAT, Input_Float };
	default: return { DXGI_FORMAT_UNKNOWN, Input_Float };
	}
}

struct ElementWriter
{
	std::vector<D3DVERTEXELEMENT9> elements;
	WORD offset = 0;

	void Add(D3DDECLTYPE type, WORD bytes, D3DDECLUSAGE usage, BYTE usageIndex = 0)
	{
		elements.push_back({ 0, offset, static_cast<BYTE>(type), D3DDECLMETHOD_DEFAULT, static_cast<BYTE>(usage), usageIndex });
		offset = static_cast<WORD>(offset + bytes);
	}

	void AddFloats(UINT count, D3DDECLUSAGE usage, BYTE usageIndex = 0)
	{
		if (count > 0)
			Add(static_cast<D3DDECLTYPE>(D3DDECLTYPE_FLOAT1 + count - 1), static_cast<WORD>(count * sizeof(float)), usage, usageIndex);
	}
};

UINT TexcoordFloats(DWORD fvf, UINT set)
{
	static const UINT kCounts[] = { 2, 3, 4, 1 };
	return kCounts[fvf >> (set * 2 + 16) & 3];
}

void AddPosition(ElementWriter& writer, DWORD fvf)
{
	if ((fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW)
	{
		writer.AddFloats(4, D3DDECLUSAGE_POSITIONT);
		return;
	}

	const UINT blended = (fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZW ? 0 : ((fvf & D3DFVF_POSITION_MASK) - D3DFVF_XYZ) / 2;
	const bool hasIndices = blended > 1 && (fvf & (D3DFVF_LASTBETA_UBYTE4 | D3DFVF_LASTBETA_D3DCOLOR)) != 0;
	const UINT betas = blended > 1 ? blended - 1 : 0;
	writer.AddFloats((fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZW ? 4 : 3, D3DDECLUSAGE_POSITION);
	writer.AddFloats(hasIndices ? betas - 1 : betas, D3DDECLUSAGE_BLENDWEIGHT);

	if (hasIndices)
	{
		writer.Add((fvf & D3DFVF_LASTBETA_UBYTE4) != 0 ? D3DDECLTYPE_UBYTE4 : D3DDECLTYPE_D3DCOLOR, sizeof(DWORD),
			D3DDECLUSAGE_BLENDINDICES);
	}
}

volatile LONG g_declarations = 0;

}

namespace Device11 {

std::vector<D3DVERTEXELEMENT9> ElementsOf(DWORD fvf)
{
	ElementWriter writer;
	AddPosition(writer, fvf);

	if ((fvf & D3DFVF_NORMAL) != 0)
		writer.AddFloats(3, D3DDECLUSAGE_NORMAL);

	if ((fvf & D3DFVF_PSIZE) != 0)
		writer.AddFloats(1, D3DDECLUSAGE_PSIZE);

	if ((fvf & D3DFVF_DIFFUSE) != 0)
		writer.Add(D3DDECLTYPE_D3DCOLOR, sizeof(DWORD), D3DDECLUSAGE_COLOR, 0);

	if ((fvf & D3DFVF_SPECULAR) != 0)
		writer.Add(D3DDECLTYPE_D3DCOLOR, sizeof(DWORD), D3DDECLUSAGE_COLOR, 1);

	const UINT sets = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;

	for (UINT set = 0; set < sets; ++set)
		writer.AddFloats(TexcoordFloats(fvf, set), D3DDECLUSAGE_TEXCOORD, static_cast<BYTE>(set));

	writer.elements.push_back(kEnd);
	return writer.elements;
}

Declaration::Declaration(IDirect3DDevice9* device, const D3DVERTEXELEMENT9* elements, DWORD fvf)
	: m_device(device)
	, m_id(static_cast<uint32_t>(InterlockedIncrement(&g_declarations)))
	, m_fvf(fvf)
{
	for (; elements->Stream != kEnd.Stream; ++elements)
	{
		m_elements.push_back(*elements);
		m_streams |= 1u << elements->Stream;
	}
}

HRESULT Declaration::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DVertexDeclaration9>(this, id == __uuidof(IUnknown) || id == __uuidof(IDirect3DVertexDeclaration9), out);
}

HRESULT Declaration::GetDeclaration(D3DVERTEXELEMENT9* elements, UINT* count)
{
	if (count == nullptr)
		return D3DERR_INVALIDCALL;

	*count = static_cast<UINT>(m_elements.size()) + 1;

	if (elements == nullptr)
		return D3D_OK;

	for (const D3DVERTEXELEMENT9& element : m_elements)
		*elements++ = element;

	*elements = kEnd;
	return D3D_OK;
}

const D3DVERTEXELEMENT9* Declaration::Find(UINT usage, UINT usageIndex) const
{
	for (const D3DVERTEXELEMENT9& element : m_elements)
	{
		if (element.Usage == usage && element.UsageIndex == usageIndex)
			return &element;
	}

	return nullptr;
}

VertexProgram::VertexProgram(const Gpu& gpu, TranslatedShader translated, bool isFixed)
	: m_gpu(gpu)
	, m_translated(std::move(translated))
	, m_isFixed(isFixed)
{
	if (!m_translated.error.empty())
		LOG("[Direct3D11] a vertex shader cannot be translated: %s", m_translated.error.c_str());
}

void VertexProgram::Precompile()
{
	Variant(0);
}

VertexVariant* VertexProgram::Variant(uint32_t inputKinds)
{
	for (const auto& variant : m_variants)
	{
		if (variant->inputKinds == inputKinds)
			return variant->shader ? variant.get() : nullptr;
	}

	std::vector<std::string> names;
	std::vector<D3D_SHADER_MACRO> macros;
	names.reserve(m_translated.inputs.size());

	for (const ShaderInput& input : m_translated.inputs)
	{
		const uint32_t kind = inputKinds >> input.slot * kInputKindBits & 3;

		if (kind == Input_Float)
			continue;

		names.push_back(Formatted("TYPE%u", input.slot));
		macros.push_back({ names.back().c_str(), kind == Input_Unsigned ? "uint4" : "int4" });
	}

	macros.push_back({ nullptr, nullptr });
	m_variants.push_back(std::make_unique<VertexVariant>());
	VertexVariant& variant = *m_variants.back();
	variant.inputKinds = inputKinds;

	if (CompileShader(m_translated.source, "vs_5_0", macros.data(), variant.code))
	{
		m_gpu.device->CreateVertexShader(variant.code->GetBufferPointer(), variant.code->GetBufferSize(), nullptr,
			variant.shader.Out());
	}

	return variant.shader ? &variant : nullptr;
}

VertexVariant* VertexProgram::For(const Declaration& declaration)
{
	uint32_t kinds = 0;

	for (const ShaderInput& input : m_translated.inputs)
	{
		if (const D3DVERTEXELEMENT9* const element = declaration.Find(input.usage, input.usageIndex))
			kinds |= FormatOf(element->Type).kind << input.slot * kInputKindBits;
	}

	return Variant(kinds);
}

ID3D11InputLayout* VertexProgram::Layout(VertexVariant& variant, const Declaration& declaration)
{
	for (const VertexVariant::Layout& known : variant.layouts)
	{
		if (known.declaration == declaration.Id())
			return known.layout.Get();
	}

	std::vector<D3D11_INPUT_ELEMENT_DESC> elements;

	for (const ShaderInput& input : m_translated.inputs)
	{
		D3D11_INPUT_ELEMENT_DESC described = { "ATTRIBUTE", AttributeIndex(input.usage, input.usageIndex), DXGI_FORMAT_R32G32B32A32_FLOAT,
			kMissingStream, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 };

		if (const D3DVERTEXELEMENT9* const element = declaration.Find(input.usage, input.usageIndex))
		{
			described.Format = FormatOf(element->Type).format;
			described.InputSlot = element->Stream;
			described.AlignedByteOffset = element->Offset;
		}
		else if (m_isFixed && input.usage == D3DDECLUSAGE_COLOR)
		{
			described.AlignedByteOffset = input.usageIndex == 0 ? kMissingWhiteOffset : kMissingZeroOffset;
		}

		elements.push_back(described);
	}

	variant.layouts.push_back({ declaration.Id(), {} });
	ComRef<ID3D11InputLayout>& layout = variant.layouts.back().layout;
	const HRESULT result = elements.empty() ? S_OK : m_gpu.device->CreateInputLayout(elements.data(), static_cast<UINT>(elements.size()),
		variant.code->GetBufferPointer(), variant.code->GetBufferSize(), layout.Out());

	if (FAILED(result))
		LOG("[Direct3D11] a vertex layout could not be created (0x%08lx)", static_cast<unsigned long>(result));

	return layout.Get();
}

PixelProgram::PixelProgram(const Gpu& gpu, TranslatedShader translated)
	: m_gpu(gpu)
	, m_translated(std::move(translated))
{
	if (!m_translated.error.empty())
		LOG("[Direct3D11] a pixel shader cannot be translated: %s", m_translated.error.c_str());
}

ID3D11PixelShader* PixelProgram::Shader()
{
	if (m_tried)
		return m_shader.Get();

	m_tried = true;
	ComRef<ID3DBlob> code;

	if (CompileShader(m_translated.source, "ps_5_0", nullptr, code))
		m_gpu.device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, m_shader.Out());

	return m_shader.Get();
}

}
