#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/GeometryRing.h"

#include <d3d9.h>

#include <cstdint>
#include <vector>

namespace Device11
{
	struct BufferPlace
	{
		ID3D11Buffer* buffer;
		UINT offset;
	};

	class BufferStore
	{
	public:
		BufferStore(const Gpu& gpu, UINT bytes, DWORD usage, UINT bindFlags);
		BufferStore(const BufferStore&) = delete;
		BufferStore& operator=(const BufferStore&) = delete;

		HRESULT Lock(UINT offset, UINT size, void** data, DWORD flags);
		void Unlock();
		bool IsRewrittenOften() const;
		UINT Size() const { return static_cast<UINT>(m_bytes.size()); }
		const uint8_t* Bytes() const { return m_bytes.data(); }

		bool Place(GeometryRing& ring, UINT first, UINT bytes, BufferPlace& place);

	private:
		bool PlaceWhole(UINT first, BufferPlace& place);

		Gpu m_gpu;
		UINT m_bindFlags;
		bool m_dynamic;
		std::vector<uint8_t> m_bytes;
		ComRef<ID3D11Buffer> m_whole;
		uint32_t m_version = 0;
		bool m_isWritten = false;
		uint32_t m_wholeVersion = 0;
		int m_rewrites = 0;

		uint32_t m_ringVersion = 0;
		uint32_t m_ringGeneration = 0;
		UINT m_ringFirst = 0;
		UINT m_ringBytes = 0;
		UINT m_ringOffset = 0;
	};
}
