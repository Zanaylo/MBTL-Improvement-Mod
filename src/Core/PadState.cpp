#include "Core/PadState.h"

#include "Core/XInputPads.h"

namespace {

XInputPads::HeldReader g_reader;
PadCombo::Buttons g_now = 0;
PadCombo::Buttons g_before = 0;

}

void PadState::Poll()
{
	g_before = g_now;
	g_now = g_reader.Read();
}

void PadState::Clear()
{
	g_now = 0;
	g_before = 0;
}

bool PadState::Pressed(PadCombo::Buttons combo)
{
	return PadCombo::Pressed(combo, g_now, g_before);
}

PadCombo::Buttons PadState::Held()
{
	return g_now;
}
