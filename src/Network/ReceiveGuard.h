#pragma once

#include <cstddef>

namespace ReceiveGuard
{
	void* __cdecl CopyGgpoPacket(void* buffer, const void* data, size_t size);
	void* __cdecl CopyMatchMessage(void* buffer, const void* data, size_t size);

	bool Install();
	void OnFrame();
	long Dropped();
}
