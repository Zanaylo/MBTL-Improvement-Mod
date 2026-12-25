#pragma once

#include "Core/ComRef.h"
#include "D3D9/Direct3D11/Gpu.h"

#include <cstdint>

namespace Device11
{
	class GeometryRing
	{
	public:
		GeometryRing(const Gpu& gpu, UINT bindFlags) : m_gpu(gpu), m_bindFlags(bindFlags) {}
		GeometryRing(const GeometryRing&) = delete;
		GeometryRing& operator=(const GeometryRing&) = delete;

		bool Write(const void* data, UINT bytes, UINT& offset);
		ID3D11Buffer* Buffer() const { return m_buffer.Get(); }
		uint32_t Generation() const { return m_generation; }

	private:
		bool Grow(UINT bytes);

		Gpu m_gpu;
		UINT m_bindFlags;
		ComRef<ID3D11Buffer> m_buffer;
		UINT m_size = 0;
		UINT m_used = 0;
		uint32_t m_generation = 1;
	};
}
