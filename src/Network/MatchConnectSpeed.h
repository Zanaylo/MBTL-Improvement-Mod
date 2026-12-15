#pragma once

#include "Network/NetcodeMap.h"
#include "Network/OperandPatch.h"

#include <vector>

namespace MatchConnectSpeed
{
	std::vector<OperandPatch> Plan(const ConnectSites& sites);

	void Install();
	void OnFrame();

	void SetEnabled(bool enabled);
	bool IsAvailable();
	bool IsActive();
}
