#include "D3D9/Direct3D11/OwnMethods.h"

#include <Windows.h>

namespace {

constexpr size_t kMostTables = 16;

struct Table
{
	void* const* methods;
	size_t count;
};

SRWLOCK g_lock = SRWLOCK_INIT;
Table g_tables[kMostTables] = {};
size_t g_count = 0;

bool KnownLocked(void* const* methods)
{
	for (size_t index = 0; index < g_count; ++index)
	{
		if (g_tables[index].methods == methods)
			return true;
	}

	return false;
}

bool ContainsLocked(const void* address)
{
	for (size_t table = 0; table < g_count; ++table)
	{
		for (size_t index = 0; index < g_tables[table].count; ++index)
		{
			if (g_tables[table].methods[index] == address)
				return true;
		}
	}

	return false;
}

}

volatile uint32_t Device11::OwnMethods::g_mark = 0;

void Device11::OwnMethods::Register(const void* object, size_t count)
{
	void* const* const methods = *static_cast<void* const* const*>(object);
	AcquireSRWLockExclusive(&g_lock);

	if (g_count < kMostTables && !KnownLocked(methods))
		g_tables[g_count++] = { methods, count };

	ReleaseSRWLockExclusive(&g_lock);
}

bool Device11::OwnMethods::Contains(const void* address)
{
	AcquireSRWLockShared(&g_lock);
	const bool found = ContainsLocked(address);
	ReleaseSRWLockShared(&g_lock);
	return found;
}
