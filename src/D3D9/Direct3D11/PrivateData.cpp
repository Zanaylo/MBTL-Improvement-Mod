#include "D3D9/Direct3D11/PrivateData.h"

#include <cstring>

Device11::PrivateData::~PrivateData()
{
	for (const Entry& entry : m_entries)
	{
		if (entry.object != nullptr)
			entry.object->Release();
	}
}

HRESULT Device11::PrivateData::Set(REFGUID key, const void* data, DWORD size, DWORD flags)
{
	if (data == nullptr)
		return D3DERR_INVALIDCALL;

	Free(key);
	Entry entry;
	entry.key = key;

	if ((flags & D3DSPD_IUNKNOWN) != 0)
	{
		entry.object = const_cast<IUnknown*>(static_cast<const IUnknown*>(data));
		entry.object->AddRef();
	}
	else
	{
		const auto* const bytes = static_cast<const uint8_t*>(data);
		entry.bytes.assign(bytes, bytes + size);
	}

	m_entries.push_back(std::move(entry));
	return D3D_OK;
}

HRESULT Device11::PrivateData::Get(REFGUID key, void* data, DWORD* size) const
{
	if (size == nullptr)
		return D3DERR_INVALIDCALL;

	for (const Entry& entry : m_entries)
	{
		if (!IsEqualGUID(entry.key, key))
			continue;

		const DWORD needed = entry.object != nullptr ? sizeof(IUnknown*) : static_cast<DWORD>(entry.bytes.size());
		const DWORD offered = *size;
		*size = needed;

		if (data == nullptr)
			return D3D_OK;

		if (offered < needed)
			return D3DERR_MOREDATA;

		if (entry.object == nullptr)
		{
			std::memcpy(data, entry.bytes.data(), needed);
			return D3D_OK;
		}

		entry.object->AddRef();
		*static_cast<IUnknown**>(data) = entry.object;
		return D3D_OK;
	}

	return D3DERR_NOTFOUND;
}

HRESULT Device11::PrivateData::Free(REFGUID key)
{
	for (auto entry = m_entries.begin(); entry != m_entries.end(); ++entry)
	{
		if (!IsEqualGUID(entry->key, key))
			continue;

		IUnknown* const object = entry->object;
		m_entries.erase(entry);

		if (object != nullptr)
			object->Release();

		return D3D_OK;
	}

	return D3DERR_NOTFOUND;
}
