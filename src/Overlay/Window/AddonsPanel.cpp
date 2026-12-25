#include "Overlay/Window/AddonsPanel.h"

#include "Addons/AddonHostTable.h"
#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/utils.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/Cards.h"
#include "Overlay/Widgets/GekkoNetInstall.h"

#include <imgui.h>

#include <cstring>

namespace {

constexpr float kControlWidth = 160.0f;
constexpr const char* kMissing = "\x01missing\x01";
constexpr DWORD kValueBytes = 256;

bool ReadStored(const std::string& section, const std::string& key, std::string& out)
{
	char value[kValueBytes] = {};
	Ini::GetString(section.c_str(), key.c_str(), kMissing, value, kValueBytes, Settings::IniPath().c_str());

	if (std::strcmp(value, kMissing) == 0)
		return false;

	out = value;
	return true;
}

void Save(const std::string& section, const AddonSetting& setting, const std::string& value)
{
	Settings::SaveString(section.c_str(), setting.key.c_str(), value.c_str());
}

void DrawToggle(const std::string& section, const AddonSetting& setting, const std::string& stored, bool hasStored)
{
	bool value = AddonSettings::ResolveToggle(setting, stored, hasStored);

	if (ImGui::Checkbox(setting.label.c_str(), &value))
		Save(section, setting, AddonSettings::FormatToggle(value));
}

void DrawChoice(const std::string& section, const AddonSetting& setting, const std::string& stored, bool hasStored)
{
	const std::string current = AddonSettings::ResolveChoice(setting, stored, hasStored);

	if (!ImGui::BeginCombo(setting.label.c_str(), current.c_str()))
		return;

	for (const std::string& choice : setting.choices)
	{
		if (ImGui::Selectable(choice.c_str(), choice == current))
			Save(section, setting, choice);
	}

	ImGui::EndCombo();
}

void DrawInt(const std::string& section, const AddonSetting& setting, const std::string& stored, bool hasStored)
{
	int value = AddonSettings::ResolveInt(setting, stored, hasStored);

	if (ImGui::InputInt(setting.label.c_str(), &value))
		Save(section, setting, AddonSettings::FormatInt(
			AddonSettings::ResolveInt(setting, AddonSettings::FormatInt(value), true)));
}

void DrawFloat(const std::string& section, const AddonSetting& setting, const std::string& stored, bool hasStored)
{
	float value = AddonSettings::ResolveFloat(setting, stored, hasStored);

	if (ImGui::InputFloat(setting.label.c_str(), &value))
		Save(section, setting, AddonSettings::FormatFloat(
			AddonSettings::ResolveFloat(setting, AddonSettings::FormatFloat(value), true)));
}

void DrawHint(const AddonSetting& setting)
{
	if (!setting.description.empty() && ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", setting.description.c_str());
}

}

void AddonsPanel::Draw()
{
	DrawTools();
	GekkoNetInstall::Draw();

	const std::vector<AddonManager::Record>& records = AddonManager::All();

	if (records.empty())
	{
		UiText::Muted("No add-ons installed. Put the add-on's folder in %s and restart the game.",
			AddonManager::Root().c_str());
		return;
	}

	for (size_t i = 0; i < records.size(); ++i)
		DrawRecord(i);
}

void AddonsPanel::DrawTools()
{
	if (ImGui::Button("Open the folder"))
		OpenInShell(AddonManager::Root());

	if (AddonManager::NeedsRestart())
		UiText::Warn("Restart the game to apply the change.");
}

void AddonsPanel::DrawRecord(size_t index)
{
	const AddonManager::Record& record = AddonManager::All()[index];

	ImGui::PushID(static_cast<int>(index));

	{
		const Cards::Scope card("##addon");

		if (card)
		{
			bool enabled = record.enabled;

			if (ImGui::Checkbox(record.manifest.name.c_str(), &enabled))
				AddonManager::SetEnabled(index, enabled);

			ImGui::SameLine();
			UiText::Muted("%s %s", record.manifest.version.c_str(), record.manifest.author.c_str());

			if (!record.manifest.description.empty())
				UiText::Muted("%s", record.manifest.description.c_str());

			if (!record.error.empty())
				UiText::Warn("Not loaded: %s.", record.error.c_str());
			else if (record.loaded)
				DrawSettings(record);
		}
	}

	ImGui::PopID();
}

void AddonsPanel::DrawSettings(const AddonManager::Record& record)
{
	if (record.manifest.settings.empty() || !ImGui::TreeNode("Settings"))
		return;

	const std::string section = AddonSettings::SectionName(record.manifest.id);

	for (const AddonSetting& setting : record.manifest.settings)
		DrawSetting(section, setting);


	ImGui::TreePop();
}

void AddonsPanel::DrawSetting(const std::string& section, const AddonSetting& setting)
{
	std::string stored;
	const bool hasStored = ReadStored(section, setting.key, stored);

	ImGui::PushID(setting.key.c_str());
	Ui::SetItemWidth(kControlWidth);

	switch (setting.type)
	{
	case AddonSetting::Type::Toggle:
		DrawToggle(section, setting, stored, hasStored);
		break;
	case AddonSetting::Type::Choice:
		DrawChoice(section, setting, stored, hasStored);
		break;
	case AddonSetting::Type::Int:
		DrawInt(section, setting, stored, hasStored);
		break;
	case AddonSetting::Type::Float:
		DrawFloat(section, setting, stored, hasStored);
		break;
	case AddonSetting::Type::Text:
		DrawTextField(section, setting, stored, hasStored);
		break;
	}

	DrawHint(setting);
	ImGui::PopID();
}

void AddonsPanel::DrawTextField(const std::string& section, const AddonSetting& setting, const std::string& stored,
	bool hasStored)
{
	const std::string id = section + "." + setting.key;
	const bool editing = m_edit.id == id;
	char shown[sizeof(m_edit.text)] = {};
	strncpy_s(shown, AddonSettings::ResolveText(setting, stored, hasStored).c_str(), _TRUNCATE);

	ImGui::InputText(setting.label.c_str(), editing ? m_edit.text : shown, sizeof(m_edit.text));

	if (ImGui::IsItemActivated())
	{
		m_edit.id = id;
		strncpy_s(m_edit.text, shown, _TRUNCATE);
	}

	if (!ImGui::IsItemDeactivatedAfterEdit() || !editing)
		return;

	Save(section, setting, m_edit.text);
	m_edit.id.clear();
}
