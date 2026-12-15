#include "Overlay/Widgets/PartnerPalettePicker.h"

#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Palette/Characters.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PalettePair.h"

#include <imgui.h>

namespace {

constexpr float kWidth = 220.0f;

std::string g_failedFile;

}

bool PartnerPalettePicker::Draw(int chara, const std::string& file, std::string& title)
{
	const int partner = Characters::PartnerOf(chara);

	if (partner < 0)
		return false;

	bool tried = false;
	bool attached = false;

	ImGui::PushID(file.c_str());
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(Characters::Name(partner));
	ImGui::SameLine();
	Ui::SetItemWidth(kWidth);

	if (ImGui::BeginCombo("##partner", title.empty() ? "Pick a palette" : title.c_str()))
	{
		if (ImGui::Selectable("Original colours"))
		{
			tried = true;
			attached = PalettePair::AttachOriginal(chara, file, title);
		}

		for (int i = 0; i < PaletteLibrary::GetCount(partner); ++i)
		{
			const std::string choice = PaletteLibrary::GetName(partner, i);
			ImGui::PushID(i);

			if (ImGui::Selectable(choice.c_str()))
			{
				tried = true;
				attached = PalettePair::AttachFile(chara, file, choice, title);
			}

			ImGui::PopID();
		}

		ImGui::EndCombo();
	}

	ImGui::PopID();

	if (tried)
		g_failedFile = attached ? std::string() : file;

	if (g_failedFile == file)
		UiText::Warn("%s", "Could not write the file.");

	return attached;
}
