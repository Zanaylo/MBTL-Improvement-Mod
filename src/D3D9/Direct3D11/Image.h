#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/Formats.h"
#include "D3D9/Direct3D11/Gpu.h"

#include <d3d9.h>

#include <cstdint>
#include <vector>

namespace Device11
{
	struct ImageShape
	{
		UINT width;
		UINT height;
		UINT levels;
		DWORD usage;
		D3DFORMAT format;
		D3DPOOL pool;
		D3DMULTISAMPLE_TYPE multisample;
		DWORD quality;
	};

	class Image
	{
	public:
		Image(const Gpu& gpu, const ImageShape& shape);
		~Image();
		Image(const Image&) = delete;
		Image& operator=(const Image&) = delete;

		const ImageShape& Shape() const { return m_shape; }
		const FormatInfo& Format() const { return *m_format; }
		UINT Levels() const { return static_cast<UINT>(m_levels.size()); }
		UINT Width(UINT level) const { return Side(m_shape.width, level); }
		UINT Height(UINT level) const { return Side(m_shape.height, level); }
		D3DSURFACE_DESC Describe(UINT level) const;

		HRESULT Lock(UINT level, const RECT* rect, DWORD flags, D3DLOCKED_RECT* out);
		HRESULT Unlock(UINT level);
		void MarkAllDirty();
		HRESULT Update(UINT level, POINT at, Image& source, UINT sourceLevel, const RECT& area);
		HRESULT UpdateFrom(Image& source);
		HRESULT ReadBack(UINT level, Image& destination, UINT destinationLevel);

		bool Prepare();
		ID3D11Texture2D* Texture() const { return m_texture.Get(); }
		ID3D11ShaderResourceView* View();
		ID3D11RenderTargetView* Target(UINT level);
		ID3D11DepthStencilView* Depth(UINT width, UINT height);
		UINT Samples() const { return m_samples; }
		void NoteDrawnInto();

	private:
		struct DepthCopy
		{
			UINT width;
			UINT height;
			ComRef<ID3D11DepthStencilView> view;
		};

		struct Level
		{
			std::vector<uint8_t> bytes;
			RECT dirty = {};
			RECT writing = {};
			bool isDirty = false;
			bool hasContent = false;
			int locks = 0;
		};

		static UINT Side(UINT size, UINT level) { return size >> level > 0 ? size >> level : 1; }

		bool IsTarget() const { return (m_shape.usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)) != 0; }
		bool MakesMips() const { return (m_shape.usage & D3DUSAGE_AUTOGENMIPMAP) != 0; }
		RECT Whole(UINT level) const;
		void EnsureBytes(UINT level);
		void AddDirty(UINT level, const RECT& area);
		bool CreateTexture();
		void Upload(UINT level);
		void UploadExpanded(UINT level, const RECT& area);
		void ForgetBytes(UINT level);
		bool ReadTexture(UINT level, std::vector<uint8_t>& bytes, UINT rowBytes, UINT rows);
		UINT ShownLevels() const;

		Gpu m_gpu;
		ImageShape m_shape;
		const FormatInfo* m_format;
		std::vector<Level> m_levels;
		std::vector<ComRef<ID3D11RenderTargetView>> m_targets;
		std::vector<uint32_t> m_expanded;
		ComRef<ID3D11Texture2D> m_texture;
		ComRef<ID3D11ShaderResourceView> m_view;
		std::vector<DepthCopy> m_depths;
		CRITICAL_SECTION m_lock;
		UINT m_viewLevels = 0;
		UINT m_samples = 1;
		bool m_anyDirty = false;
		bool m_failed = false;
		bool m_gpuIsNewer = false;
		bool m_mipsAreOld = false;
	};
}
