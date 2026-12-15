#pragma once

#include "Overlay/Debug/DebugSection.h"

class ReplayDebugSection : public IDebugSection
{
public:
	const char* Title() const override { return "Replay takeover"; }
	void Draw() override;
};
