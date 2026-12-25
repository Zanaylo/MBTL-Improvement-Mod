#include "D3D9/Direct3D11/BufferStore.h"

namespace {

constexpr int kMostRewrites = 2;

}

Device11::BufferStore::BufferStore(const Gpu& gpu, UINT bytes, DWORD usage, UINT bindFlags)
	: m_gpu(gpu)
	, m_bindFlags(bindFlags)
	, m_dynamic((usage & D3DUSAGE_DYNAMIC) != 0)
	, m_bytes(bytes)
{
}

HRESULT Device11::BufferStore::Lock(UINT offset, UINT size, void** data, DWORD flags)
{
	if (data == nullptr || offset > m_bytes.size() || size > m_bytes.size() - offset)
		return D3DERR_INVALIDCALL;

	*data = m_bytes.data() + offset;

	if ((flags & D3DLOCK_READONLY) == 0)
	{
		++m_version;
		m_isWritten = true;
	}

	return D3D_OK;
}

void Device11::BufferStore::Unlock()
{
	if (!m_isWritten)
		return;

	++m_version;
	m_isWritten = false;
}

bool Device11::BufferStore::IsRewrittenOften() const
{
	return m_dynamic || m_rewrites > kMostRewrites;
}

bool Device11::BufferStore::PlaceWhole(UINT first, BufferPlace& place)
{
	if (!m_whole)
	{
		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = Size();
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = m_bindFlags;
		const D3D11_SUBRESOURCE_DATA content = { m_bytes.data(), 0, 0 };

		if (FAILED(m_gpu.device->CreateBuffer(&desc, &content, m_whole.Out())))
			return false;

		m_wholeVersion = m_version;
	}

	if (m_wholeVersion != m_version)
	{
		m_gpu.context->UpdateSubresource(m_whole.Get(), 0, nullptr, m_bytes.data(), 0, 0);
		m_wholeVersion = m_version;
		++m_rewrites;
	}

	place = { m_whole.Get(), first };
	return true;
}

bool Device11::BufferStore::Place(GeometryRing& ring, UINT first, UINT bytes, BufferPlace& place)
{
	if (first >= m_bytes.size() || bytes == 0)
		return false;

	if (!IsRewrittenOften())
		return PlaceWhole(first, place);

	if (bytes > m_bytes.size() - first)
		bytes = Size() - first;

	const bool isThere = m_ringVersion == m_version && m_ringGeneration == ring.Generation() && first >= m_ringFirst &&
		first + bytes <= m_ringFirst + m_ringBytes;

	if (!isThere)
	{
		if (!ring.Write(m_bytes.data() + first, bytes, m_ringOffset))
			return false;

		m_ringVersion = m_version;
		m_ringGeneration = ring.Generation();
		m_ringFirst = first;
		m_ringBytes = bytes;
	}

	place = { ring.Buffer(), m_ringOffset + first - m_ringFirst };
	return true;
}
