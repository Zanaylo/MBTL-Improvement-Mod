#pragma once

#include "Network/NetcodeChoice.h"
#include "Network/NetcodeMap.h"
#include "Network/OperandPatch.h"

#include <vector>

namespace TimeSyncPatch
{
	constexpr int kGameInterval = 240;
	constexpr int kShortestInterval = 60;

	NetcodeChoice::Values Resolve(const NetcodeChoice::Values& chosen, bool stayLevel);
	std::vector<OperandPatch> Plan(const PacingSites& sites, const NetcodeChoice::Values& wanted);

	bool Install();
}
