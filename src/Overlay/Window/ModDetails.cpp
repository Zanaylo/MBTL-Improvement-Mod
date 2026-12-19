#include "Overlay/Window/ModDetails.h"

#include "Core/TextList.h"
#include "Core/utils.h"
#include "Game/ModLayout.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Stages/StageImport.h"

#include <cstdio>

namespace {

constexpr float kClashListHeight = 160.0f;
constexpr float kOptionWidth = 220.0f;
constexpr const char* kListJoint = ", ";

const ImVec4 kGameplayColour(0.95f, 0.70f, 0.35f, 1.0f);

std::string OptionValueOf(const ModPacks::Pack& pack, const ModOption& option)
{
	const auto found = pack.optionValues.find(option.key);
	return ModOptions::Resolve(option, found != pack.optionValues.end() ? found->second : std::string());
}

void WarnIssue(const ModRules::Issue& issue)
{
	const char* const other = issue.other.c_str();

	switch (issue.kind)
	{
	case ModRules::IssueKind::MissingRequirement:
		UiText::Warn("Needs %s, which is not installed.", other);
		return;
	case ModRules::IssueKind::DisabledRequirement:
		UiText::Warn("Needs %s, which is off.", other);
		return;
	case ModRules::IssueKind::Conflict:
		UiText::Warn("Does not work with %s. Turn one of them off.", other);
		return;
	case ModRules::IssueKind::ShouldBeAbove:
		UiText::Warn("Should be above %s in the list. Sort by rules fixes it.", other);
		return;
	case ModRules::IssueKind::ShouldBeBelow:
		UiText::Warn("Should be below %s in the list. Sort by rules fixes it.", other);
		return;
	}
}

std::string Joined(const std::vector<std::string>& items)
{
	std::string joined;

	for (const std::string& item : items)
		joined += (joined.empty() ? "" : kListJoint) + item;

	return joined;
}

void SplitClashes(const std::vector<ModPacks::Clash>& clashes, std::vector<ModPacks::Clash>& won,
	std::vector<ModPacks::Clash>& lost)
{
	won.clear();
	lost.clear();

	for (const ModPacks::Clash& clash : clashes)
		(clash.wins ? won : lost).push_back(clash);
}

}

bool ModDetails::Draw(int index, char* status, int statusSize)
{
	const ModPacks::Pack* const pack = ModPacks::At(index);

	if (pack == nullptr)
	{
		UiText::Muted("Pick a mod or add-on in the list to see its details.");
		return false;
	}

	Refresh(index);

	if (!ImGui::BeginTabBar("##moddetails"))
		return false;

	bool changed = false;

	if (ImGui::BeginTabItem("About"))
	{
		DrawAbout(*pack);
		changed = DrawOptions(index, *pack) || changed;
		changed = DrawProblems(index, *pack, status, statusSize) || changed;
		DrawStages(index, *pack, status, statusSize);
		changed = DrawRemove(index, *pack, status, statusSize) || changed;
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Files"))
	{
		DrawFiles();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Conflicts"))
	{
		DrawConflicts();
		ImGui::EndTabItem();
	}

	ImGui::EndTabBar();
	return changed;
}

void ModDetails::Release()
{
	std::vector<std::string>().swap(m_files);
	std::vector<ModPacks::Clash>().swap(m_won);
	std::vector<ModPacks::Clash>().swap(m_lost);
	std::vector<int>().swap(m_shown);
	m_revision = -1;
	m_index = -1;
}

void ModDetails::Refresh(int index)
{
	if (m_revision == ModPacks::Revision() && m_index == index)
		return;

	m_revision = ModPacks::Revision();
	m_index = index;
	m_files = ModPacks::FilesOf(index);
	SplitClashes(ModPacks::ClashesOf(index), m_won, m_lost);
	m_filesDirty = true;
}

void ModDetails::DrawAbout(const ModPacks::Pack& pack)
{
	const ModManifest& manifest = pack.manifest;

	ImGui::TextUnformatted(manifest.name.c_str());

	if (!manifest.version.empty())
	{
		ImGui::SameLine();
		ImGui::TextDisabled("%s", manifest.version.c_str());
	}

	if (!manifest.author.empty())
		UiText::Muted("by %s", manifest.author.c_str());

	if (!manifest.category.empty())
		UiText::Muted("Category: %s", manifest.category.c_str());

	if (!manifest.description.empty())
		ImGui::TextWrapped("%s", manifest.description.c_str());

	if (!manifest.described)
		UiText::Muted("No mod.ini, so it is listed by its folder name.");

	UiText::Muted("%d file(s)", pack.files);

	if (!manifest.requirements.empty())
		UiText::Muted("Needs: %s", Joined(manifest.requirements).c_str());

	if (pack.gameplayFiles > 0)
	{
		UiText::Warn("%d file(s) change gameplay. Online, the other player needs this mod too, or the match "
			"will desync.", pack.gameplayFiles);
	}

	if (manifest.HasWebLink())
	{
		if (ImGui::SmallButton("Open the mod's page"))
			OpenInShell(manifest.url);

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", manifest.url.c_str());

		ImGui::SameLine();
	}

	if (ImGui::SmallButton("Open its folder"))
		OpenInShell(pack.path);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", pack.path.c_str());
}

bool ModDetails::DrawOptions(int index, const ModPacks::Pack& pack)
{
	if (pack.manifest.options.empty())
		return false;

	ImGui::Spacing();
	ImGui::SeparatorText("Options");

	bool changed = false;

	for (const ModOption& option : pack.manifest.options)
	{
		ImGui::PushID(option.key.c_str());
		const std::string current = OptionValueOf(pack, option);

		if (option.kind == ModOption::Kind::Toggle)
		{
			bool on = ModOptions::IsOn(option, current);

			if (ImGui::Checkbox(option.label.c_str(), &on))
				changed = ModPacks::SetOption(index, option.key, on ? ModOptions::kOn : ModOptions::kOff) || changed;
		}
		else
		{
			Ui::SetItemWidth(kOptionWidth);

			if (ImGui::BeginCombo(option.label.c_str(), current.c_str()))
			{
				for (const std::string& choice : option.choices)
				{
					const bool selected = TextList::SameNoCase(choice, current);

					if (ImGui::Selectable(choice.c_str(), selected))
						changed = ModPacks::SetOption(index, option.key, choice) || changed;

					if (selected)
						ImGui::SetItemDefaultFocus();
				}

				ImGui::EndCombo();
			}
		}

		if (!option.description.empty() && ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", option.description.c_str());

		ImGui::PopID();
	}

	return changed;
}

bool ModDetails::DrawProblems(int index, const ModPacks::Pack& pack, char* status, int statusSize)
{
	bool changed = false;

	if (!pack.wrapper.empty())
	{
		UiText::Warn("The files are inside an extra folder, %s, so the game cannot find them.", pack.wrapper.c_str());

		if (ImGui::SmallButton("Fix the folder"))
			changed = ModPacks::Unwrap(index, status, statusSize);
	}

	if (pack.beaten > 0)
	{
		UiText::Warn("%d file(s) here are overridden by %s, which is higher in the list.", pack.beaten,
			pack.beatenBy.c_str());
	}

	const std::vector<ModRules::Issue> issues = pack.issues;

	for (size_t i = 0; i < issues.size(); ++i)
	{
		ImGui::PushID(static_cast<int>(i));
		changed = DrawIssue(issues[i]) || changed;
		ImGui::PopID();
	}

	return changed;
}

bool ModDetails::DrawIssue(const ModRules::Issue& issue)
{
	WarnIssue(issue);

	if (issue.kind != ModRules::IssueKind::DisabledRequirement)
		return false;

	if (!ImGui::SmallButton("Turn it on"))
		return false;

	ModPacks::SetEnabled(issue.otherIndex, true);
	return true;
}

void ModDetails::DrawStages(int index, const ModPacks::Pack& pack, char* status, int statusSize)
{
	for (const PackStages::Folder& folder : pack.stages)
	{
		ImGui::PushID(folder.number);

		const int owner = ModPacks::StageOwner(folder.number, index);
		const ModPacks::Pack* const other = ModPacks::At(owner);

		if (other != nullptr)
		{
			UiText::Warn("Stage %d is also in %s. Install as a stage gives it a free number.", folder.number,
				other->manifest.name.c_str());
		}
		else
		{
			UiText::Muted("Has stage %d (%s).", folder.number, PackStages::FolderName(folder.number).c_str());
		}

		ImGui::BeginDisabled(StageImport::IsBusy());

		if (ImGui::SmallButton("Install as a stage"))
		{
			const std::string path = pack.path + "\\bg\\" + PackStages::FolderName(folder.number);
			const bool started = StageImport::InstallFolder(path.c_str(), pack.manifest.name.c_str());

			snprintf(status, statusSize, "%s", started
				? "Installing. Restart the game when it finishes."
				: StageImport::StatusText());
		}

		ImGui::EndDisabled();

		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		{
			ImGui::SetTooltip("Adds the stage to the game's stage list with the next free number. The game reads "
				"that list at startup, so restart the game after.");
		}

		ImGui::PopID();
	}
}

bool ModDetails::DrawRemove(int index, const ModPacks::Pack& pack, char* status, int statusSize)
{
	ImGui::Spacing();
	ImGui::Separator();

	if (ImGui::SmallButton("Move to the Recycle Bin..."))
		ImGui::OpenPopup("##removemod");

	if (!ImGui::BeginPopup("##removemod"))
		return false;

	ImGui::Text("Move %s to the Recycle Bin?", pack.manifest.name.c_str());

	bool removed = false;

	if (ImGui::Button("Yes, remove it"))
	{
		removed = ModPacks::Uninstall(index, status, statusSize);
		ImGui::CloseCurrentPopup();
	}

	ImGui::SameLine();

	if (ImGui::Button("Cancel"))
		ImGui::CloseCurrentPopup();

	ImGui::EndPopup();
	return removed;
}

void ModDetails::DrawFiles()
{
	Ui::SetItemWidth(-1.0f);

	if (ImGui::InputTextWithHint("##modfilefilter", "Filter the files", m_filter.InputBuf,
		IM_ARRAYSIZE(m_filter.InputBuf)))
	{
		m_filter.Build();
		m_filesDirty = true;
	}

	if (m_filesDirty)
	{
		m_shown.clear();

		for (int i = 0; i < static_cast<int>(m_files.size()); ++i)
		{
			if (m_filter.PassFilter(m_files[i].c_str()))
				m_shown.push_back(i);
		}

		m_filesDirty = false;
	}

	UiText::Muted("%d of %d file(s). Orange files change gameplay.", static_cast<int>(m_shown.size()),
		static_cast<int>(m_files.size()));

	if (!ImGui::BeginChild("##modfiles", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
	{
		ImGui::EndChild();
		return;
	}

	ImGuiListClipper clipper;
	clipper.Begin(static_cast<int>(m_shown.size()));

	while (clipper.Step())
	{
		for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
		{
			const std::string& key = m_files[m_shown[row]];

			if (ModLayout::ChangesGameplay(key))
				ImGui::TextColored(kGameplayColour, "%s", key.c_str());
			else
				ImGui::TextUnformatted(key.c_str());
		}
	}

	ImGui::EndChild();
}

void ModDetails::DrawConflicts()
{
	if (m_won.empty() && m_lost.empty())
	{
		UiText::Muted("No file of this mod is in another mod that is on.");
		return;
	}

	char title[96] = {};
	sprintf_s(title, "Replaced by a mod higher in the list (%d)", static_cast<int>(m_lost.size()));
	ImGui::SeparatorText(title);
	DrawClashList("##lost", m_lost);

	sprintf_s(title, "Used from this mod (%d)", static_cast<int>(m_won.size()));
	ImGui::SeparatorText(title);
	DrawClashList("##won", m_won);
}

void ModDetails::DrawClashList(const char* id, const std::vector<ModPacks::Clash>& clashes)
{
	if (clashes.empty())
	{
		UiText::Muted("None.");
		return;
	}

	if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter,
		ImVec2(0.0f, Ui::Scaled(kClashListHeight))))
	{
		return;
	}

	ImGui::TableSetupColumn("File");
	ImGui::TableSetupColumn("Other mod");
	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableHeadersRow();

	ImGuiListClipper clipper;
	clipper.Begin(static_cast<int>(clashes.size()));

	while (clipper.Step())
	{
		for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(clashes[row].key.c_str());
			ImGui::TableNextColumn();
			ImGui::TextDisabled("%s", clashes[row].other.c_str());
		}
	}

	ImGui::EndTable();
}
