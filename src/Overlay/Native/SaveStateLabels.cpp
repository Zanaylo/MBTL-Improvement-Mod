#include "Overlay/Native/SaveStateLabels.h"

#include <cstdio>

namespace {

constexpr char kSelected[] = "  < Selected";
constexpr char kNotSelected[] = "            ";

static_assert(sizeof(kSelected) == sizeof(kNotSelected), "SetItemWord refuses a longer word");

}

void SaveStateLabels::Slot(int slot, bool saved, bool selected, char* out, size_t size)
{
	sprintf_s(out, size, "Slot %2d %s%s", slot + 1, saved ? "[Saved]" : "[Empty]", selected ? kSelected : kNotSelected);
}

void SaveStateLabels::Action(const char* word, int slot, char* out, size_t size)
{
	sprintf_s(out, size, "%s (Slot %2d)", word, slot + 1);
}
