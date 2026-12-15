#include "Overlay/Widgets/PaletteCreditField.h"

#include "Core/interfaces.h"
#include "Network/PaletteHub/PaletteHubCredit.h"
#include "Network/PaletteHub/PaletteHubSession.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"

#include <imgui.h>

#include <cstring>

namespace {

constexpr float kFieldWidth = 220.0f;

std::vector<std::string> OwnNames()
{
	return { g_settings.paletteCreator, PaletteHubSession::Current().name };
}

}

void PaletteCreditField::Prefill(const std::vector<std::string>& fileAuthors)
{
	const std::vector<std::string> suggestions = PaletteHubCredit::Suggest(fileAuthors, OwnNames());

	m_typedForAll = PaletteHubCredit::Agree(suggestions);
	strncpy_s(m_text, m_typedForAll && !suggestions.empty() ? suggestions.front().c_str() : "", _TRUNCATE);
}

void PaletteCreditField::Clear()
{
	m_text[0] = '\0';
	m_typedForAll = false;
}

void PaletteCreditField::Draw()
{
	ImGui::TextUnformatted("Credits (original author)");
	Ui::SetItemWidth(kFieldWidth);
	ImGui::InputText("##credit", m_text, sizeof(m_text));

	UiText::Muted("%s", m_typedForAll
		? "Leave it empty if you made the palette."
		: "Leave it empty to use the Author saved in each palette.");
}

std::vector<std::string> PaletteCreditField::Resolve(const std::vector<std::string>& fileAuthors) const
{
	return PaletteHubCredit::Resolve(m_text, PaletteHubCredit::Suggest(fileAuthors, OwnNames()), m_typedForAll);
}
