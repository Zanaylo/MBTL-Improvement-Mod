#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/Counted.h"
#include "D3D9/Direct3D11/Gpu.h"
#include "D3D9/Direct3D11/ShaderTranslator.h"

#include <d3d9.h>
#include <d3dcommon.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace Device11
{
	constexpr UINT kMissingStream = 16;
	constexpr UINT kMissingWhiteOffset = 16;
	constexpr UINT kMissingZeroOffset = 32;

	class Declaration final : public Counted<IDirect3DVertexDeclaration9>
	{
	public:
		Declaration(IDirect3DDevice9* device, const D3DVERTEXELEMENT9* elements, DWORD fvf = 0);

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override { return DropReference(); }
		HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override { return GiveDevice(m_device, device); }
		HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9* elements, UINT* count) override;

		const D3DVERTEXELEMENT9* Find(UINT usage, UINT usageIndex) const;
		const std::vector<D3DVERTEXELEMENT9>& Elements() const { return m_elements; }
		uint32_t Id() const { return m_id; }
		DWORD Fvf() const { return m_fvf; }
		uint32_t Streams() const { return m_streams; }

	private:
		IDirect3DDevice9* m_device;
		std::vector<D3DVERTEXELEMENT9> m_elements;
		uint32_t m_id;
		uint32_t m_streams = 0;
		DWORD m_fvf;
	};

	std::vector<D3DVERTEXELEMENT9> ElementsOf(DWORD fvf);

	struct VertexVariant
	{
		struct Layout
		{
			uint32_t declaration;
			ComRef<ID3D11InputLayout> layout;
		};

		uint32_t inputKinds = 0;
		ComRef<ID3D11VertexShader> shader;
		ComRef<ID3DBlob> code;
		std::vector<Layout> layouts;
	};

	class VertexProgram
	{
	public:
		VertexProgram(const Gpu& gpu, TranslatedShader translated, bool isFixed = false);

		const TranslatedShader& Info() const { return m_translated; }
		VertexVariant* For(const Declaration& declaration);
		ID3D11InputLayout* Layout(VertexVariant& variant, const Declaration& declaration);
		void Precompile();

	private:
		VertexVariant* Variant(uint32_t inputKinds);

		Gpu m_gpu;
		TranslatedShader m_translated;
		bool m_isFixed;
		std::vector<std::unique_ptr<VertexVariant>> m_variants;
	};

	class PixelProgram
	{
	public:
		PixelProgram(const Gpu& gpu, TranslatedShader translated);

		const TranslatedShader& Info() const { return m_translated; }
		ID3D11PixelShader* Shader();

	private:
		Gpu m_gpu;
		TranslatedShader m_translated;
		ComRef<ID3D11PixelShader> m_shader;
		bool m_tried = false;
	};

	template <typename Interface, typename Program>
	class ShaderObject final : public Counted<Interface>
	{
	public:
		ShaderObject(IDirect3DDevice9* device, const Gpu& gpu, const DWORD* tokens)
			: m_device(device)
			, m_tokens(tokens, tokens + ShaderTokenCount(tokens))
			, m_program(gpu, TranslateShader(m_tokens.data(), m_tokens.size()))
		{
		}

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
		{
			return AnswerInterface<Interface>(this, id == __uuidof(IUnknown) || id == __uuidof(Interface), out);
		}

		ULONG STDMETHODCALLTYPE AddRef() override { return this->TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override { return this->DropReference(); }
		HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override { return GiveDevice(m_device, device); }

		HRESULT STDMETHODCALLTYPE GetFunction(void* data, UINT* size) override
		{
			if (size == nullptr)
				return D3DERR_INVALIDCALL;

			const UINT needed = static_cast<UINT>(m_tokens.size() * sizeof(DWORD));
			const UINT offered = *size;
			*size = needed;

			if (data == nullptr)
				return D3D_OK;

			if (offered < needed)
				return D3DERR_INVALIDCALL;

			memcpy(data, m_tokens.data(), needed);
			return D3D_OK;
		}

		Program& Translated() { return m_program; }

	private:
		IDirect3DDevice9* m_device;
		std::vector<DWORD> m_tokens;
		Program m_program;
	};

	using VertexShader = ShaderObject<IDirect3DVertexShader9, VertexProgram>;
	using PixelShader = ShaderObject<IDirect3DPixelShader9, PixelProgram>;
}
