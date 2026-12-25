#pragma once

#include "Core/PadCombo.h"

namespace PadState
{
	void Poll();
	void Clear();

	bool Pressed(PadCombo::Buttons combo);
	PadCombo::Buttons Held();
}
