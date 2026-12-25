#include "Overlay/Window/ModsPanel.h"

#include "Core/TextList.h"
#include "Core/utils.h"
#include "Game/GameRestart.h"
#include "Game/ModFiles.h"
#include "Game/ModPacks.h"
#include "Overlay/Framework/DropRouter.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/GekkoNetInstall.h"
#include "Overlay/Widgets/ListRow.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace {

constexpr const char* kDropConsumer = "mods";
constexpr int kDropPriority = 10;
constexpr float kListShare = 0.48f;
constexpr float kMinListHeight = 160.0f;
constexpr float kRowCoverWidth = 72.0f;
constexpr float kRowCoverHeight = 48.0f;
constexpr float kMinTextWidth = 120.0f;
constexpr float kSearchWidth = 200.0f;
constexpr float kFooterLines = 4.0f;
constexpr const char* kZipFilter = "A mod (*.zip)\0*.zip\0All files\0*.*\0";
constexpr const char* kRowPayload = "MBTL_MOD_ROW";
constexpr const char* kRemovePopup = "##removemodfrommenu";
constexpr int kNoIndex = -1;

const ImVec4 kUserText(0.45f, 0.90f, 0.50f, 1.0f);
const ImVec4 kGameplayColour(0.95f, 0.70f, 0.35f, 1.0f);
const ImVec4 kProblemColour(0.95f, 0.55f, 0.45f, 1.0f);

void HoverTip(const char* text)
{
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("%s", text);
}

ImVec2 RowCover()
{
	return Ui::Scaled(kRowCoverWidth, kRowCoverHeight);
}

bool DrawRowSwitch(float rowHeight, bool& value)
{
	const float offset = (std::max)(0.0f, (rowHeight - ImGui::GetFrameHeight()) * 0.5f);

	ImGui::BeginGroup();

	if (offset > 0.0f)
		ImGui::Dummy(ImVec2(0.0f, offset));

	const bool changed = ImGui::Checkbox("##on", &value);
	ImGui::EndGroup();
	return changed;
}

}

void ModsPanel::Draw()
{
	EnsureDropConsumer();
	DropRouter::SetActive(kDropConsumer, true);
	m_art.BeginFrame();
	TakeInstalls();

	if (!ImGui::BeginTabBar("##modstabs"))
		return;

	if (ImGui::BeginTabItem("Mods"))
	{
		GekkoNetInstall::Draw();
		DrawTools();
		DrawListTools();

		const ImVec2 room = ImGui::GetContentRegionAvail();
		const float height = (std::max)(room.y - ImGui::GetFrameHeightWithSpacing() * kFooterLines,
			Ui::Scaled(kMinListHeight));

		DrawList(ImVec2(room.x * kListShare, height));
		ImGui::SameLine();

		if (ImGui::BeginChild("##moddetailpane", ImVec2(0.0f, height), ImGuiChildFlags_Borders))
			DrawDetails();

		ImGui::EndChild();

		DrawRemovePopup();
		ApplyMove();
		DrawFooter();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Help"))
	{
		DrawHelp();
		ImGui::EndTabItem();
	}

	ImGui::EndTabBar();

	if (!m_dirty)
		return;

	m_dirty = false;
	ModFiles::Rescan();
}

void ModsPanel::OnClosed()
{
	DropRouter::SetActive(kDropConsumer, false);
	m_art.Release();
	m_details.Release();
	m_addonDetails.Release();
}

void ModsPanel::TakeInstalls()
{
	std::string picked;

	if (m_zipDialog.TakeResult(picked) && !picked.empty())
		Install(picked);

	if (m_folderDialog.TakeResult(picked) && !picked.empty())
		Install(picked);

	ProcessQueue();
}

void ModsPanel::EnsureDropConsumer()
{
	if (m_dropRegistered)
		return;

	m_dropRegistered = true;
	DropRouter::Register({ kDropConsumer, { "zip" }, true, kDropPriority },
		[this](const std::vector<std::string>& paths)
		{
			for (const std::string& path : paths)
				Install(path);
		});
}

void ModsPanel::Install(const std::string& source)
{
	m_queue.push_back(source);
	m_changed = true;
}

void ModsPanel::ProcessQueue()
{
	if (m_queue.empty() || ModPacks::IsInstalling())
		return;

	ModPacks::BeginInstall(m_queue.front());
	m_queue.erase(m_queue.begin());
}

void ModsPanel::DrawTools()
{
	if (ImGui::Button("Install a zip...") && !m_zipDialog.IsRunning())
		m_zipDialog.BeginOpen("Choose a mod", kZipFilter);

	HoverTip("You can also drop a zip or a folder on the game window.");
	ImGui::SameLine();

	if (ImGui::Button("Install a folder...") && !m_folderDialog.IsRunning())
		m_folderDialog.BeginFolder("Choose a mod's folder");

	HoverTip("Copies the folder into your mods. The original stays where it is.");
	ImGui::SameLine();

	if (ImGui::Button("Open the folder"))
		OpenInShell(ModPacks::Root());

	ImGui::SameLine();
	ImGui::BeginDisabled(ModPacks::IsScanning());

	if (ImGui::Button("Rescan"))
		ModPacks::RequestScan();

	ImGui::EndDisabled();
	ImGui::SameLine();

	if (ImGui::Button("Sort by rules"))
	{
		if (ModPacks::SortByRules())
			MarkChanged();
		else
			snprintf(m_status, sizeof(m_status), "The mods' rules contradict each other, so nothing was moved.");
	}

	HoverTip("Moves each mod to where its mod.ini asks to be.");

	if (m_profiles.Draw())
		MarkChanged();

	if (ModPacks::IsInstalling() || !m_queue.empty())
		UiText::Muted("%s", ModPacks::InstallStatus().c_str());
	else if (ModPacks::IsScanning())
		UiText::Muted("Looking for changes in the mods folder...");
	else if (m_status[0] != '\0')
		UiText::Muted("%s", m_status);
}

void ModsPanel::DrawListTools()
{
	Ui::SetItemWidth(kSearchWidth);

	if (ImGui::InputTextWithHint("##modsearch", "Search", m_search.InputBuf, IM_ARRAYSIZE(m_search.InputBuf)))
		m_search.Build();

	ImGui::SameLine();

	if (ImGui::Button("All on"))
	{
		ModPacks::SetAllEnabled(true);
		MarkChanged();
	}

	ImGui::SameLine();

	if (ImGui::Button("All off"))
	{
		ModPacks::SetAllEnabled(false);
		MarkChanged();
	}
}

void ModsPanel::DrawList(const ImVec2& size)
{
	if (ImGui::BeginChild("##modlist", size, ImGuiChildFlags_Borders))
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const float inner = ImGui::GetContentRegionAvail().x;
		const float used = ImGui::GetFrameHeight() + RowCover().x + style.ItemSpacing.x * 2.0f;
		const float textWidth = (std::max)(Ui::Scaled(kMinTextWidth), inner - used);

		DrawUserRow(textWidth);

		for (int i = 0; i < ModPacks::Count(); ++i)
			DrawRow(i, textWidth);

		DrawAddons(textWidth);
	}

	ImGui::EndChild();
}

void ModsPanel::DrawUserRow(float textWidth)
{
	const ImVec2 cover = RowCover();

	ImGui::PushID("##userfiles");

	if (ListRow::Begin(false, cover.y))
		OpenInShell(ModFiles::Root());

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", ModFiles::Root());

	if (ImGui::BeginPopup(ListRow::kMenu))
	{
		if (ImGui::MenuItem("Open its folder"))
			OpenInShell(ModFiles::Root());

		ImGui::EndPopup();
	}

	m_art.DrawPlaceholder("Your files", cover);
	ImGui::SameLine();

	ImGui::BeginGroup();
	ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textWidth);
	ImGui::TextColored(kUserText, "Your files");
	ImGui::PopTextWrapPos();
	ImGui::TextDisabled("%d file(s) - always on, always first", ModFiles::OwnCount());
	ImGui::EndGroup();

	ImGui::PopID();
}

void ModsPanel::DrawRow(int index, float textWidth)
{
	const ModPacks::Pack* const pack = ModPacks::At(index);

	if (pack == nullptr || !Matches(*pack))
		return;

	const ImVec2 cover = RowCover();
	const bool selected = m_pick == Pick::Mod && TextList::SameNoCase(m_selected, pack->id);

	ImGui::PushID(index);

	if (ListRow::Begin(selected, cover.y))
	{
		m_pick = Pick::Mod;
		m_selected = pack->id;
	}

	DrawDragAndDrop(index, *pack);
	DrawRowMenu(index, *pack);

	bool enabled = pack->enabled;

	if (DrawRowSwitch(cover.y, enabled))
	{
		const int extra = ModPacks::SetEnabled(index, enabled);

		if (extra > 0)
			snprintf(m_status, sizeof(m_status), "%d mod(s) it needs were turned on too.", extra);

		MarkChanged();
	}

	ImGui::SameLine();
	m_art.DrawFile(pack->preview, pack->manifest.name, cover);
	ImGui::SameLine();

	ImGui::BeginGroup();

	if (!pack->enabled)
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);

	ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textWidth);
	ImGui::TextUnformatted(pack->manifest.name.c_str());
	ImGui::PopTextWrapPos();

	if (!pack->enabled)
		ImGui::PopStyleColor();

	ImGui::TextDisabled("%d file(s)", pack->files);
	DrawRowBadges(*pack);
	ImGui::EndGroup();

	ImGui::PopID();
}

void ModsPanel::DrawRowBadges(const ModPacks::Pack& pack)
{
	if (pack.gameplayFiles > 0)
	{
		ImGui::SameLine();
		ImGui::TextColored(kGameplayColour, "gameplay");
		HoverTip("Changes gameplay. Online, the other player needs it too.");
	}

	if (!pack.issues.empty() || !pack.wrapper.empty())
	{
		ImGui::SameLine();
		ImGui::TextColored(kProblemColour, "(!)");
		HoverTip("Needs attention. Select it to see why.");
	}

	if (pack.beaten > 0)
	{
		ImGui::SameLine();
		ImGui::TextDisabled("partly replaced");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("%d file(s) are used from %s instead.", pack.beaten,
				pack.beatenBy.c_str());
		}
	}
}

void ModsPanel::DrawRowMenu(int index, const ModPacks::Pack& pack)
{
	if (!ImGui::BeginPopup(ListRow::kMenu))
		return;

	const int last = ModPacks::Count() - 1;
	int to = kNoIndex;

	if (ImGui::MenuItem("Move to the top", nullptr, false, index > 0))
		to = 0;

	if (ImGui::MenuItem("Move up", nullptr, false, index > 0))
		to = index - 1;

	if (ImGui::MenuItem("Move down", nullptr, false, index < last))
		to = index + 1;

	if (ImGui::MenuItem("Move to the bottom", nullptr, false, index < last))
		to = last;

	if (to != kNoIndex)
	{
		m_moveFrom = index;
		m_moveTo = to;
	}

	ImGui::Separator();

	if (ImGui::MenuItem("Only this mod on"))
	{
		ModPacks::SetAllEnabled(false);
		ModPacks::SetEnabled(index, true);
		MarkChanged();
	}

	if (ImGui::MenuItem("Open its folder"))
		OpenInShell(pack.path);

	ImGui::Separator();

	if (ImGui::MenuItem("Move to the Recycle Bin..."))
	{
		m_removeId = pack.id;
		m_removeName = pack.manifest.name;
		m_openRemove = true;
	}

	ImGui::EndPopup();
}

void ModsPanel::DrawAddons(float textWidth)
{
	const std::vector<AddonManager::Record>& addons = AddonManager::All();

	if (addons.empty())
		return;

	ImGui::Spacing();
	ImGui::SeparatorText("Add-ons");

	for (int i = 0; i < static_cast<int>(addons.size()); ++i)
		DrawAddonRow(i, addons[i], textWidth);
}

void ModsPanel::DrawAddonRow(int index, const AddonManager::Record& record, float textWidth)
{
	if (!MatchesAddon(record))
		return;

	const ImVec2 cover = RowCover();
	const bool selected = m_pick == Pick::Addon && TextList::SameNoCase(m_selected, record.manifest.id);

	ImGui::PushID(100000 + index);

	if (ListRow::Begin(selected, cover.y))
	{
		m_pick = Pick::Addon;
		m_selected = record.manifest.id;
	}

	DrawAddonMenu(record);

	bool enabled = record.enabled;

	if (DrawRowSwitch(cover.y, enabled))
		AddonManager::SetEnabled(record.manifest.id, enabled);

	ImGui::SameLine();
	m_art.DrawFile(record.preview, record.manifest.name, cover);
	ImGui::SameLine();

	ImGui::BeginGroup();

	if (!record.enabled)
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);

	ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textWidth);
	ImGui::TextUnformatted(record.manifest.name.c_str());
	ImGui::PopTextWrapPos();

	if (!record.enabled)
		ImGui::PopStyleColor();

	const char* const state = !record.error.empty() ? "error"
		: !record.enabled ? "off"
		: record.loaded ? "loaded"
		: "on";

	if (!record.manifest.version.empty())
		ImGui::TextDisabled("%s - %s", record.manifest.version.c_str(), state);
	else
		ImGui::TextDisabled("%s", state);

	if (!record.error.empty())
	{
		ImGui::SameLine();
		ImGui::TextColored(kProblemColour, "(!)");
		HoverTip("Needs attention. Select it to see why.");
	}

	ImGui::EndGroup();
	ImGui::PopID();
}

void ModsPanel::DrawAddonMenu(const AddonManager::Record& record)
{
	if (!ImGui::BeginPopup(ListRow::kMenu))
		return;

	if (ImGui::MenuItem(record.enabled ? "Turn off" : "Turn on"))
		AddonManager::SetEnabled(record.manifest.id, !record.enabled);

	if (ImGui::MenuItem("Open its folder"))
		OpenInShell(record.folder);

	ImGui::EndPopup();
}

void ModsPanel::DrawDragAndDrop(int index, const ModPacks::Pack& pack)
{
	if (ImGui::BeginDragDropSource())
	{
		ImGui::SetDragDropPayload(kRowPayload, &index, sizeof(index));
		ImGui::TextUnformatted(pack.manifest.name.c_str());
		ImGui::EndDragDropSource();
	}

	if (!ImGui::BeginDragDropTarget())
		return;

	if (const ImGuiPayload* const payload = ImGui::AcceptDragDropPayload(kRowPayload))
	{
		m_moveFrom = *static_cast<const int*>(payload->Data);
		m_moveTo = index;
	}

	ImGui::EndDragDropTarget();
}

void ModsPanel::DrawRemovePopup()
{
	if (m_openRemove)
	{
		m_openRemove = false;
		ImGui::OpenPopup(kRemovePopup);
	}

	if (!ImGui::BeginPopup(kRemovePopup))
		return;

	ImGui::Text("Move %s to the Recycle Bin?", m_removeName.c_str());

	if (ImGui::Button("Yes, remove it"))
	{
		const int index = IndexOfId(m_removeId);

		if (index != kNoIndex && ModPacks::Uninstall(index, m_status, sizeof(m_status)))
			MarkChanged();

		ImGui::CloseCurrentPopup();
	}

	ImGui::SameLine();

	if (ImGui::Button("Cancel"))
		ImGui::CloseCurrentPopup();

	ImGui::EndPopup();
}

void ModsPanel::ApplyMove()
{
	if (m_moveFrom != kNoIndex && m_moveTo != kNoIndex && ModPacks::MoveTo(m_moveFrom, m_moveTo))
		MarkChanged();

	m_moveFrom = kNoIndex;
	m_moveTo = kNoIndex;
}

void ModsPanel::DrawDetails()
{
	if (m_pick == Pick::Addon)
	{
		const AddonManager::Record* const record = AddonManager::Find(m_selected);

		if (record != nullptr)
		{
			m_addonDetails.Draw(*record);
			return;
		}

		UiText::Muted("Pick a mod or add-on in the list to see its details.");
		return;
	}

	if (m_details.Draw(SelectedIndex(), m_status, sizeof(m_status)))
		MarkChanged();
}

void ModsPanel::DrawFooter()
{
	if (ModPacks::Count() == 0 && AddonManager::Count() == 0)
	{
		UiText::Muted("No mods installed. Install a zip, or drop a mod's folder into %s.",
			ModPacks::Root().c_str());
		return;
	}

	if (ModPacks::Count() > 0)
		UiText::Good("%d file(s) from %d mod(s) are in use.", ModPacks::FileCount(), ModPacks::EnabledCount());

	if (ModPacks::IssueCount() > 0)
		UiText::Warn("%d problem(s) need attention. The mods marked (!) say why.", ModPacks::IssueCount());

	if (!m_changed && !AddonManager::NeedsRestart())
		return;

	UiText::Warn("Add-ons, stage lists and some sound effects are only read when the game starts. "
		"Restart the game to apply every change.");
}

void ModsPanel::DrawHelp()
{
	ImGui::TextWrapped("A mod is a folder that uses MBTL's file paths. For example, a mod that replaces stage 1 "
		"textures only holds bg\\bg001. Install a zip or drop the folder in yourself. It shows up in the list "
		"within a second, with no restart.");

	ImGui::Spacing();
	ImGui::TextWrapped("While this window is open you can also drop zips and folders on the game window to "
		"install them.");

	ImGui::Spacing();
	ImGui::SeparatorText("Turning a mod off");
	ImGui::TextWrapped("The game uses its original file again the next time it loads it, on the next match or "
		"screen. Nothing is copied over the game and dataNNN.bin archives are never touched, so removing every "
		"mod leaves your install exactly as Steam put it.");

	ImGui::Spacing();
	ImGui::SeparatorText("When two mods change the same file");
	ImGui::TextWrapped("The mod higher in the list wins that file only. The rest of the lower mod still applies. "
		"Drag a mod up or down, or right-click it, to choose which one wins. The Conflicts tab of a mod lists "
		"every shared file and which mod wins it.");

	ImGui::Spacing();
	ImGui::TextWrapped("Files are looked up in this order:");
	ImGui::BulletText("Your files (the top row, MBTL-IM\\Mods)");
	ImGui::BulletText("This list, top to bottom (MBTL-IM\\Packs and mods)");
	ImGui::BulletText("MBTL's own archives, for everything else");

	ImGui::Spacing();
	ImGui::SeparatorText("Profiles");
	ImGui::TextWrapped("A profile saves which mods are on and their order. Pick one to switch the whole list at "
		"once. A * after its name means the list changed since it was saved.");

	ImGui::Spacing();
	ImGui::SeparatorText("Making a mod");
	ImGui::TextWrapped("Put your files at the same paths the game uses, and add a mod.ini to give it a name. "
		"A folder without one still works and is listed by its folder name.");

	ImGui::Spacing();
	ImGui::TextUnformatted("[Mod]\nName = Sunset Bridge\nAuthor = you\nVersion = 1.0\nNote = A brighter sky.");

	ImGui::Spacing();
	ImGui::SeparatorText("Online");
	ImGui::TextWrapped("Mods stay loaded when you play online. Art and sound only change what you see, but a mod "
		"with data or script files changes gameplay and will desync with the other player.");
}

bool ModsPanel::Matches(const ModPacks::Pack& pack) const
{
	if (!m_search.IsActive())
		return true;

	const ModManifest& manifest = pack.manifest;

	return m_search.PassFilter(manifest.name.c_str()) || m_search.PassFilter(manifest.author.c_str()) ||
		m_search.PassFilter(manifest.category.c_str()) || m_search.PassFilter(pack.id.c_str());
}

bool ModsPanel::MatchesAddon(const AddonManager::Record& record) const
{
	if (!m_search.IsActive())
		return true;

	const AddonManifest& manifest = record.manifest;

	return m_search.PassFilter(manifest.name.c_str()) || m_search.PassFilter(manifest.author.c_str()) ||
		m_search.PassFilter(manifest.id.c_str());
}

int ModsPanel::SelectedIndex() const
{
	if (m_pick != Pick::Mod)
		return kNoIndex;

	return IndexOfId(m_selected);
}

int ModsPanel::IndexOfId(const std::string& id) const
{
	for (int i = 0; i < ModPacks::Count(); ++i)
	{
		if (TextList::SameNoCase(ModPacks::At(i)->id, id))
			return i;
	}

	return kNoIndex;
}

void ModsPanel::MarkChanged()
{
	m_dirty = true;
	m_changed = true;
}
