#include "Overlay/Widgets/SubPaletteLabel.h"

#include "Palette/PaletteFile.h"

namespace {

constexpr const char* kLabels[PaletteFile::kSubPalettes] = { "Main", "Extra 1", "Extra 2", "Extra 3" };

}

const char* SubPaletteLabel::Of(int sub)
{
	return sub >= 0 && sub < PaletteFile::kSubPalettes ? kLabels[sub] : "";
}
