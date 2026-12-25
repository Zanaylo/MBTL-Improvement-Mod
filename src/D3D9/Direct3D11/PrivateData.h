#pragma once

#include <Windows.h>
#include <d3d9.h>

#include <cstdint>
#include <vector>

namespace Device11
{
	class PrivateData
	{
	public:
		PrivateData() = default;
		PrivateData(const PrivateData&) = delete;
		PrivateData& operator=(const PrivateData&) = delete;
		~PrivateData();

		HRESULT Set(REFGUID key, const void* data, DWORD size, DWORD flags);
		HRESULT Get(REFGUID key, void* data, DWORD* size) const;
		HRESULT Free(REFGUID key);

	private:
		struct Entry
		{
			GUID key = {};
			IUnknown* object = nullptr;
			std::vector<uint8_t> bytes;
		};

		std::vector<Entry> m_entries;
	};
}
