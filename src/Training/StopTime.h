#pragma once

#include <cstdint>

namespace StopTime
{
	bool Initialize();
	bool IsAvailable();

	bool ApplyAll(int frames);

	void RequestOneShot(int frames);
	void ServiceRequest();

	uint64_t GetApplyCount();
	uint64_t GetRejectCount();
	const char* GetLastRejectReason();
}
