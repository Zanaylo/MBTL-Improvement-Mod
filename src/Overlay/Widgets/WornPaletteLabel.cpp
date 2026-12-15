#include "Overlay/Widgets/WornPaletteLabel.h"

#include "Core/utils.h"
#include "Palette/Characters.h"
#include "Palette/PalettePair.h"

std::string WornPaletteLabel::Of(int chara, const char* worn)
{
	if (worn == nullptr || worn[0] == '\0')
		return kDefault;

	const int main = Characters::MainOf(chara);

	if (main >= 0 && PalettePair::IsCompanion(chara, worn))
		return Formatted("From the %s palette", Characters::Name(main));

	return worn;
}
