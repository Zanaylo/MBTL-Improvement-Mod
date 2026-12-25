#include "Training/SaveStates/LoadShortcut.h"

#include "Core/interfaces.h"

namespace {

constexpr LoadShortcut::Direction kList[LoadShortcut::kDirections] = {
	{ 0, "Off" },
	{ 9, "Up-Right + Reset" },
	{ 7, "Up-Left + Reset" },
	{ 8, "Up + Reset" },
	{ 6, "Right + Reset" },
	{ 4, "Left + Reset" },
	{ 3, "Down-Right + Reset" },
	{ 2, "Down + Reset" },
	{ 1, "Down-Left + Reset" },
};

}

const LoadShortcut::Direction& LoadShortcut::At(int index)
{
	return kList[index >= 0 && index < kDirections ? index : 0];
}

int LoadShortcut::Selected()
{
	for (int i = 0; i < kDirections; ++i)
	{
		if (kList[i].lever == g_settings.loadStateDirection)
			return i;
	}

	return 0;
}

void LoadShortcut::Select(int index)
{
	g_settings.loadStateDirection = At(index).lever;
	Settings::SaveInt("Training", "LoadStateDirection", g_settings.loadStateDirection);
}
