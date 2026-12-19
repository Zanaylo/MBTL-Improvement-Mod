#pragma once

namespace PumpWait
{
	bool Install();
	void Apply();
	void Shutdown();

	bool IsActive();
	bool IsSkippingPostPresent();
}
