#include "D3D9/Direct3D11/GeometryRing.h"

#include <cstring>

namespace {

constexpr UINT kFirstSize = 4 * 1024 * 1024;
constexpr UINT kAlignment = 16;

}

bool Device11::GeometryRing::Grow(UINT bytes)
{
	UINT size = m_size == 0 ? kFirstSize : m_size;
	while (size < bytes)
		size *= 2;

	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = size;
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = m_bindFlags;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	if (FAILED(m_gpu.device->CreateBuffer(&desc, nullptr, m_buffer.Out())))
	{
		m_size = 0;
		return false;
	}

	m_size = size;
	m_used = size;
	return true;
}

bool Device11::GeometryRing::Write(const void* data, UINT bytes, UINT& offset)
{
	if (bytes > m_size && !Grow(bytes))
		return false;

	const bool restarts = m_used + bytes > m_size;

	if (restarts)
	{
		m_used = 0;
		++m_generation;
	}

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (FAILED(m_gpu.context->Map(m_buffer.Get(), 0, restarts ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &mapped)))
		return false;

	std::memcpy(static_cast<uint8_t*>(mapped.pData) + m_used, data, bytes);
	m_gpu.context->Unmap(m_buffer.Get(), 0);
	offset = m_used;
	m_used = (m_used + bytes + kAlignment - 1) / kAlignment * kAlignment;
	return true;
}
