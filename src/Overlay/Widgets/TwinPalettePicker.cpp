#include "Overlay/Widgets/TwinPalettePicker.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Palette/Characters.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteTwins.h"

#include <imgui.h>

#include <cstring>

namespace {

constexpr float kWidth = 220.0f;
constexpr const char* kNone = "None";

std::string g_failedFile;

const char* TitleOf(const PaletteCatalog::Character& twin, const std::string& file)
{
	for (const PaletteCatalog::Palette& palette : twin.palettes)
	{
		if (_stricmp(palette.file.c_str(), file.c_str()) == 0)
			return palette.title.c_str();
	}

	return kNone;
}

bool Link(int chara, const std::string& file, const std::string& twinFile)
{
	const bool linked = PaletteTwins::Link(chara, file, twinFile);
	g_failedFile = linked ? std::string() : file;

	if (linked)
		PaletteChoice::RefreshTwin(chara, file.c_str());

	return linked;
}

void DrawToggle()
{
	if (ImGui::Checkbox("Wear matching palettes together", &g_settings.paletteMatchMaids))
		Settings::SaveBool("Palette", "MatchMaids", g_settings.paletteMatchMaids);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", "When you play Hisui & Kohaku, wearing a palette on one puts its matching palette on the "
			"other. If each wears a different pair when the match starts, Hisui's pair is used.");
}

}

bool TwinPalettePicker::Draw(int chara, const std::string& file, const PaletteCatalog::Character& twin)
{
	const std::string current = PaletteTwins::Of(chara, file);
	bool changed = false;

	ImGui::PushID(file.c_str());
	ImGui::Text("Matching %s palette", Characters::Name(twin.chara));
	Ui::SetItemWidth(kWidth);

	if (ImGui::BeginCombo("##twin", TitleOf(twin, current)))
	{
		if (ImGui::Selectable(kNone, current.empty()))
			changed = Link(chara, file, std::string());

		for (const PaletteCatalog::Palette& palette : twin.palettes)
		{
			const bool selected = _stricmp(palette.file.c_str(), current.c_str()) == 0;
			ImGui::PushID(palette.file.c_str());

			if (ImGui::Selectable(palette.title.c_str(), selected))
				changed = Link(chara, file, palette.file);

			ImGui::PopID();
		}

		ImGui::EndCombo();
	}

	ImGui::PopID();

	if (g_failedFile == file)
		UiText::Warn("%s", "Could not write the file.");

	DrawToggle();
	return changed;
}
