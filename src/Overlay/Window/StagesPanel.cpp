#include "Overlay/Window/StagesPanel.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Game/GameRestart.h"
#include "Overlay/ComboNav.h"
#include "Overlay/Panels/StageTuning.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/BoldText.h"
#include "Overlay/Widgets/ListRow.h"
#include "Overlay/Widgets/ModStyle.h"
#include "Overlay/Window/StageFieldsWindow.h"
#include "Overlay/WindowManager.h"
#include "Stages/CharacterLight.h"
#include "Stages/HiddenStages.h"
#include "Stages/StageBloom.h"
#include "Stages/CurrentStage.h"
#include "Stages/StageCardPictures.h"
#include "Stages/StageCards.h"
#include "Stages/StageImage.h"
#include "Stages/StageImport.h"
#include "Stages/StagePicker.h"
#include "Stages/StageRevision.h"
#include "Stages/StageTable.h"
#include "Stages/StageThumbs.h"

#include <imgui.h>

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

using Entry = StageLibrary::Entry;

constexpr float kStrengthWidth = 200.0f;
constexpr int kMostLight = 100;
constexpr int kMostBloom = 200;

void StrengthSlider(const char* label, int* value, int most, const char* key, bool available, const char* status,
	const char* help)
{
	if (!available)
	{
		UiText::Warn("%s: %s", label, status);
		return;
	}

	Ui::SetItemWidth(kStrengthWidth);
	ImGui::SliderInt(label, value, 0, most, "%d%%");

	if (ImGui::IsItemDeactivatedAfterEdit())
		Settings::SaveInt("Stages", key, *value);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", help);
}

constexpr float kListHeight = 260.0f;
constexpr float kFolderColumn = 90.0f;
constexpr float kSizeColumn = 80.0f;
constexpr float kActionColumn = 70.0f;
constexpr float kCheckboxGap = 24.0f;
constexpr float kProgressWidth = 260.0f;
constexpr float kPercent = 100.0f;
constexpr float kReplaceWidth = 260.0f;
constexpr int kHiddenPerLine = 3;
constexpr int kFirstSheetLast = 20;

constexpr ImGuiTableFlags kTableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
	ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY;

constexpr float kSidebarWidth = 340.0f;
constexpr float kThumbWidth = 28.0f;
constexpr float kThumbHeight = 74.0f;
constexpr float kPreviewWidth = 70.0f;
constexpr float kPreviewHeight = 220.0f;
constexpr float kRounding = 4.0f;
constexpr float kSearchWidth = 200.0f;
constexpr float kLeastBody = 240.0f;
constexpr float kRestartReserve = 52.0f;
constexpr float kLeastWrap = 100.0f;
constexpr float kRowPadding = 20.0f;
constexpr float kDetailGap = 14.0f;
constexpr float kDetailComboWidth = 240.0f;
constexpr const char* kPictures[] = { "thumbnail", "vs_background", "menu_background" };
constexpr const char* kModel = "\\bg.fbx.bin";

bool ContainsNoCase(const std::string& haystack, const char* needle)
{
	if (needle == nullptr || needle[0] == '\0')
		return true;

	const size_t length = strlen(needle);

	for (size_t at = 0; at + length <= haystack.size(); ++at)
	{
		if (_strnicmp(haystack.c_str() + at, needle, length) == 0)
			return true;
	}

	return false;
}

bool DrawFilterPill(const char* label, bool active)
{
	ImGui::PushStyleColor(ImGuiCol_Button, active ? ModStyle::kAccent : ModStyle::kCard);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? ModStyle::kAccentBright : ModStyle::kCardEdge);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, active ? ModStyle::kAccent : ModStyle::kCardEdge);
	ImGui::PushStyleColor(ImGuiCol_Text, active ? ModStyle::kAccentText : ModStyle::kText);

	const bool clicked = ImGui::Button(label);
	ImGui::PopStyleColor(4);
	return clicked;
}

bool HasModel(int number)
{
	return GetFileAttributesA((StageLibrary::FolderOf(number) + kModel).c_str()) != INVALID_FILE_ATTRIBUTES;
}

void CardLabel(int card, int templateCard, char* out, size_t size)
{
	if (card < 0)
	{
		sprintf_s(out, size, "Default (%d)", templateCard);
		return;
	}

	sprintf_s(out, size, "%d, sheet %d", card, card <= kFirstSheetLast ? 1 : 2);
}

void OwnLabel(const GameStages::Own& own, char* out, size_t size)
{
	sprintf_s(out, size, "%03d  %s", own.number, own.name.c_str());
}

void TrackLabel(int id, const std::vector<GameStages::Track>& tracks, char* out, size_t size)
{
	const auto found = std::find_if(tracks.begin(), tracks.end(), [id](const GameStages::Track& track) { return track.id == id; });

	sprintf_s(out, size, "%03d  %s", id, found == tracks.end() ? "not in bgm.txt" : found->file.c_str());
}

void ShowFields(int number, const std::string& name)
{
	const WindowContainer* const container = WindowManager::GetInstance().GetContainer();
	StageFieldsWindow* const window = container != nullptr ?
		container->GetWindow<StageFieldsWindow>(WindowType_StageFields) : nullptr;

	if (window != nullptr)
		window->Show(number, name);
}

void Megabytes(uint32_t bytes, char* out, size_t size)
{
	sprintf_s(out, size, "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
}

}

void StagesPanel::OnClosed()
{
	m_art.Release();
}

void StagesPanel::Draw()
{
	m_art.BeginFrame();
	TakeDialogs();
	PumpQueue();
	Refresh();

	if (ImGui::BeginTabBar("##stagetabs"))
	{
		if (ImGui::BeginTabItem("Installed stages"))
		{
			DrawInstalled();
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Add stages"))
		{
			DrawAdd();
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Help"))
		{
			DrawHelp();
			ImGui::EndTabItem();
		}

		ImGui::EndTabBar();
	}

	DrawRestart();
}

void StagesPanel::Refresh()
{
	const uint32_t revision = StageRevision::Current();
	const bool learned = GameStages::Learned() && GameStages::TracksLearned();

	if (revision == m_revision && learned == m_learned)
		return;

	m_revision = revision;
	m_learned = learned;

	StageLibrary::Snapshot(m_entries);
	GameStages::Snapshot(m_own);
	GameStages::HiddenSnapshot(m_hidden);
	GameStages::TrackSnapshot(m_tracks);
	HiddenStages::Snapshot(m_unlocked);
	StageReplacements::Snapshot(m_replaced);
	StageThumbs::Assign(m_thumbs);
	m_lastCard = StageThumbs::LastCard();

	m_own.erase(std::remove_if(m_own.begin(), m_own.end(),
		[](const GameStages::Own& own) { return own.number == StageLibrary::kRandomStage; }), m_own.end());

	if (m_replaceNumber == 0 && !m_own.empty())
		m_replaceNumber = m_own.front().number;

	std::vector<int> free;
	StageLibrary::FreeNumbers(free);

	m_freeNumbers = static_cast<int>(free.size());
	m_pickerUsed = StagePicker::Used();
	m_pickerCapacity = StagePicker::Capacity();
	m_templateCard = GameStages::TemplateCard();

	Gather();
}

void StagesPanel::TakeDialogs()
{
	std::string picked;

	if (m_sourceDialog.TakeResult(picked) && !picked.empty())
	{
		m_queue.clear();
		StageImport::Scan(picked.c_str());
		BuildRows();
	}

	picked.clear();

	if (m_folderDialog.TakeResult(picked) && !picked.empty())
		StageImport::InstallFolder(picked.c_str(), nullptr);

	picked.clear();

	if (m_replaceDialog.TakeResult(picked) && !picked.empty())
		StageImport::ReplaceFolder(picked.c_str(), m_replaceNumber);
}

void StagesPanel::BuildRows()
{
	m_rows.assign(static_cast<size_t>(StageImport::OfferCount()), Row());

	for (int i = 0; i < StageImport::OfferCount(); ++i)
		strncpy_s(m_rows[i].name, StageImport::OfferAt(i)->name.c_str(), _TRUNCATE);
}

void StagesPanel::PumpQueue()
{
	if (m_queue.empty() || StageImport::IsBusy())
		return;

	std::vector<int> indices;
	std::vector<const char*> names;

	for (int index : m_queue)
	{
		if (index < 0 || index >= static_cast<int>(m_rows.size()))
			continue;

		indices.push_back(index);
		names.push_back(m_rows[index].name);
	}

	m_queue.clear();

	if (!indices.empty())
		StageImport::InstallMany(indices.data(), names.data(), static_cast<int>(indices.size()));
}

void StagesPanel::Queue(int index)
{
	if (!Queued(index))
		m_queue.push_back(index);
}

bool StagesPanel::Queued(int index) const
{
	return std::find(m_queue.begin(), m_queue.end(), index) != m_queue.end();
}

bool StagesPanel::Unlocked(int number) const
{
	return std::find(m_unlocked.begin(), m_unlocked.end(), number) != m_unlocked.end();
}

std::string StagesPanel::PictureOf(int number, int card) const
{
	for (const char* name : kPictures)
	{
		const std::string path = StageImage::Find(number, name);

		if (!path.empty())
			return path;
	}

	return StageCardPictures::PathOf(card == StageLibrary::kTemplateCard ? m_templateCard : card);
}

void StagesPanel::Gather()
{
	m_listed.clear();

	for (const GameStages::Own& own : m_own)
	{
		const auto replaced = std::find_if(m_replaced.begin(), m_replaced.end(),
			[&own](const StageReplacements::Replacement& replacement) { return replacement.number == own.number; });
		const bool isReplaced = replaced != m_replaced.end();
		const bool remodelled = isReplaced && HasModel(own.number);

		Listed row = { own.number, false, own.listed, isReplaced, remodelled, own.name, "MBTL",
			PictureOf(own.number, own.card) };

		if (isReplaced)
		{
			row.from = (remodelled ? "in place of " + own.name + ", " : std::string("MBTL, changed by ")) +
				StageLibrary::FolderOf(own.number);
			row.name = replaced->renamed && !replaced->name.empty() ? replaced->name : own.name;
		}

		m_listed.push_back(row);
	}

	for (const Entry& entry : m_entries)
	{
		if (entry.removed)
			continue;

		Listed row = { entry.number, true, entry.shown, false, false, entry.name, entry.game + ", " + entry.folder,
			PictureOf(entry.number, entry.card) };
		m_listed.push_back(row);
	}

	std::sort(m_listed.begin(), m_listed.end(), [](const Listed& a, const Listed& b) { return a.number < b.number; });
}

void StagesPanel::DrawInstalled()
{
	DrawHidden();
	ImGui::Separator();

	if (m_listed.empty())
	{
		UiText::Muted("The game's stage list is not read yet. It is read when the game starts.");
		return;
	}

	int gameCount = 0;
	int addedCount = 0;

	for (const Listed& row : m_listed)
	{
		addedCount += row.yours ? 1 : 0;
		gameCount += row.yours ? 0 : 1;
	}

	m_live = CurrentStage::InBattle();
	StageTuning::DrawPlacement(m_live);
	DrawListHeader(gameCount, addedCount);

	std::vector<const Listed*> rows;
	Filter(rows);

	const Listed* selected = nullptr;

	for (const Listed* row : rows)
		selected = row->number == m_selected ? row : selected;

	if (selected == nullptr && !rows.empty())
	{
		selected = rows.front();
		m_selected = selected->number;
	}

	ImGui::Spacing();

	const float reserve = StageImport::NeedsRestart() ? Ui::Scaled(kRestartReserve) : 0.0f;
	const float height = (std::max)(Ui::Scaled(kLeastBody), ImGui::GetContentRegionAvail().y - reserve);

	DrawList(rows, height);
	ImGui::SameLine();
	DrawDetail(selected, height);
}

void StagesPanel::DrawListHeader(int gameCount, int addedCount)
{
	ImGui::SetNextItemWidth(Ui::Scaled(kSearchWidth));
	ImGui::InputTextWithHint("##stagesearch", "Search stages", m_search, sizeof(m_search));

	char all[48] = {};
	char game[48] = {};
	char added[48] = {};
	sprintf_s(all, "All (%d)###stAll", static_cast<int>(m_listed.size()));
	sprintf_s(game, "MBTL (%d)###stGame", gameCount);
	sprintf_s(added, "Added (%d)###stAdded", addedCount);

	ImGui::SameLine();

	if (DrawFilterPill(all, m_filterMode == FilterMode::All))
		m_filterMode = FilterMode::All;

	ImGui::SameLine();

	if (DrawFilterPill(game, m_filterMode == FilterMode::Game))
		m_filterMode = FilterMode::Game;

	ImGui::SameLine();

	if (DrawFilterPill(added, m_filterMode == FilterMode::Added))
		m_filterMode = FilterMode::Added;

	ImGui::SameLine();
	UiText::Muted("%d/%d stages. Picker: %d of %d slots, %d free stage number(s).", static_cast<int>(m_listed.size()),
		StageTable::Numbers(), m_pickerUsed, m_pickerCapacity, m_freeNumbers);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", StageTable::StatusText());

	if (m_pickerCapacity > 0 && m_pickerUsed >= m_pickerCapacity)
		UiText::Warn("The picker is full at %d stage(s). Untick one to make room.", m_pickerCapacity);
}

void StagesPanel::Filter(std::vector<const Listed*>& out) const
{
	out.clear();

	for (const Listed& row : m_listed)
	{
		if (m_filterMode == FilterMode::Game && row.yours)
			continue;

		if (m_filterMode == FilterMode::Added && !row.yours)
			continue;

		if (!ContainsNoCase(row.name, m_search) && !ContainsNoCase(row.from, m_search))
			continue;

		out.push_back(&row);
	}
}

void StagesPanel::DrawList(const std::vector<const Listed*>& rows, float height)
{
	if (ImGui::BeginChild("##stagelist", ImVec2(Ui::Scaled(kSidebarWidth), height), ImGuiChildFlags_Borders))
	{
		if (rows.empty())
			UiText::Muted("No stages match the current filter.");

		for (const Listed* row : rows)
			DrawListRow(*row);
	}

	ImGui::EndChild();
}

void StagesPanel::DrawThumb(const Listed& row, const ImVec2& box)
{
	const ImVec2 corner = ImGui::GetCursorScreenPos();
	ImDrawList* const draw = ImGui::GetWindowDrawList();

	char badge[16] = {};
	sprintf_s(badge, "#%d", row.number);

	m_art.DrawFile(row.picture, row.picture.empty() ? badge : row.name, box);
	draw->AddRect(corner, ImVec2(corner.x + box.x, corner.y + box.y), ImGui::GetColorU32(ModStyle::kCardEdge),
		Ui::Scaled(kRounding));
}

void StagesPanel::DrawListRow(const Listed& row)
{
	const ImVec2 thumb = Ui::Scaled(kThumbWidth, kThumbHeight);
	const float wrap = (std::max)(Ui::Scaled(kLeastWrap), ImGui::GetContentRegionAvail().x - thumb.x -
		Ui::Scaled(kRowPadding));

	ImGui::PushID(row.number);

	if (ListRow::Begin(row.number == m_selected, thumb.y))
		m_selected = row.number;

	DrawThumb(row, thumb);
	ImGui::SameLine();

	char detail[96] = {};
	sprintf_s(detail, "#%d  %s%s", row.number,
		row.yours ? (row.shown ? "added" : "off - added") : (row.remodelled ? "replaced - MBTL" : row.replaced ?
			"changed - MBTL" : "MBTL"), row.number == m_live ? "  [Live]" : "");

	const bool live = row.number == m_live;

	if (live)
		ImGui::PushStyleColor(ImGuiCol_Text, UiText::GoodColour());

	ListRow::Texts(row.name.c_str(), detail, wrap);

	if (live)
		ImGui::PopStyleColor();
	DrawRowMenu(row);
	ImGui::PopID();
}

void StagesPanel::DrawRowMenu(const Listed& row)
{
	if (!ImGui::BeginPopup(ListRow::kMenu))
		return;

	m_selected = row.number;

	const bool idle = !StageImport::IsBusy();

	if (row.yours && ImGui::MenuItem("Enabled", nullptr, row.shown, idle))
		StageImport::SetInGame(row.number, !row.shown);

	if (ImGui::MenuItem("Rename", nullptr, false, idle))
	{
		m_renaming = -1;
		m_focusRename = true;
	}

	if (ImGui::MenuItem("Advanced"))
		ShowFields(row.number, row.name);

	if (row.replaced && ImGui::MenuItem("Restore", nullptr, false, idle))
		StageImport::Restore(row.number);

	if (row.yours && ImGui::MenuItem("Remove", nullptr, false, idle))
		StageImport::Remove(row.number);

	if (ImGui::MenuItem("Main menu background", nullptr, g_settings.menuBackgroundStage == row.number))
	{
		g_settings.menuBackgroundStage = g_settings.menuBackgroundStage == row.number ? 0 : row.number;
		Settings::SaveInt("Stages", "MenuBackgroundStage", g_settings.menuBackgroundStage);
	}

	ImGui::EndPopup();
}

void StagesPanel::DrawDetail(const Listed* row, float height)
{
	if (ImGui::BeginChild("##stagedetail", ImVec2(0.0f, height), ImGuiChildFlags_Borders))
	{
		if (row == nullptr)
		{
			UiText::Muted("Pick a stage on the left.");
		}
		else
		{
			ImGui::PushID(row->number);
			DrawThumb(*row, Ui::Scaled(kPreviewWidth, kPreviewHeight));

			ImGui::SameLine(0.0f, Ui::Scaled(kDetailGap));
			ImGui::BeginGroup();

			BoldText::Draw(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), ImGui::GetColorU32(ModStyle::kText),
				row->name.c_str());
			ImGui::Dummy(BoldText::Size(row->name.c_str()));

			UiText::Muted("Stage #%d - %s", row->number, row->from.c_str());

			if (row->number == m_live)
				ImGui::TextColored(UiText::GoodColour(), "Playing on this stage right now.");

			if (row->number >= StageTable::Numbers())
				UiText::Warn("This number needs the bigger stage table.");

			ImGui::Spacing();
			DrawRename(*row);
			DrawActions(*row);
			DrawMenuBackground(*row);
			DrawTuning(*row);

			ImGui::EndGroup();
			ImGui::PopID();
		}

		ImGui::Spacing();
		ImGui::Separator();
		DrawLighting();
	}

	ImGui::EndChild();
}

void StagesPanel::DrawActions(const Listed& row)
{
	ImGui::BeginDisabled(StageImport::IsBusy());

	if (row.yours)
	{
		bool shown = row.shown;

		if (ImGui::Checkbox("Enabled in stage select", &shown))
			StageImport::SetInGame(row.number, shown);

		const auto entry = std::find_if(m_entries.begin(), m_entries.end(),
			[&row](const Entry& candidate) { return candidate.number == row.number; });

		if (entry != m_entries.end())
		{
			ImGui::BeginGroup();
			UiText::Muted("Card");
			DrawCard(*entry);
			UiText::Muted("Battle music");
			DrawMusic(*entry);
			ImGui::EndGroup();
		}

		if (ImGui::SmallButton("Remove"))
			StageImport::Remove(row.number);

		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Deletes %s. The game keeps the stage until you restart.",
				StageLibrary::FolderOf(row.number).c_str());
	}

	if (row.replaced)
	{
		if (ImGui::SmallButton("Restore"))
			StageImport::Restore(row.number);

		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Deletes the files in %s. The game's own stage comes back after a restart.",
				StageLibrary::FolderOf(row.number).c_str());
	}

	ImGui::EndDisabled();
}

void StagesPanel::DrawRename(const Listed& row)
{
	if (m_renaming != row.number)
	{
		m_renaming = row.number;
		strncpy_s(m_rename, row.name.c_str(), _TRUNCATE);
	}

	if (m_focusRename)
	{
		ImGui::SetKeyboardFocusHere();
		m_focusRename = false;
	}

	Ui::SetItemWidth(kDetailComboWidth);
	const bool entered = ImGui::InputText("##rename", m_rename, sizeof(m_rename), ImGuiInputTextFlags_EnterReturnsTrue);

	const bool changed = !StageImport::IsBusy() && m_rename[0] != '\0' && row.name != m_rename;

	ImGui::SameLine();
	ImGui::BeginDisabled(!changed);

	if ((ImGui::Button("Rename") || entered) && changed)
		StageImport::Rename(row.number, m_rename);

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip(row.yours || row.replaced ? "Writes the name into %s\\stage.txt. It shows after a restart." :
			"Writes the name into a new %s\\stage.txt. The model stays the game's. Restore brings the old name back. "
			"It shows after a restart.", StageLibrary::FolderOf(row.number).c_str());
}

void StagesPanel::DrawTuning(const Listed& row)
{
	if (ImGui::SmallButton("Advanced"))
		ShowFields(row.number, row.name);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Camera, fog, shadows, bloom and smoothing for this stage.");

	ImGui::SameLine();
	StageTuning::DrawDefault(row.number);

	ImGui::Spacing();
	StageTuning::DrawColourAndSize(row.number);
}

void StagesPanel::DrawMenuBackground(const Listed& row)
{
	bool menu = g_settings.menuBackgroundStage == row.number;

	if (ImGui::Checkbox("Main menu background", &menu))
	{
		g_settings.menuBackgroundStage = menu ? row.number : 0;
		Settings::SaveInt("Stages", "MenuBackgroundStage", g_settings.menuBackgroundStage);
	}

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("For testing. The main menu always shows this stage's background instead of a random one. It "
			"applies the next time the main menu opens. Untick it to go back to a random stage.");
}

void StagesPanel::DrawHidden()
{
	ImGui::SeparatorText("Hidden stages");

	if (m_hidden.empty())
	{
		UiText::Muted("The game has no hidden stages.");
		return;
	}

	for (size_t i = 0; i < m_hidden.size(); ++i)
	{
		const GameStages::Own& own = m_hidden[i];

		if (i % kHiddenPerLine != 0)
			ImGui::SameLine(0.0f, Ui::Scaled(kCheckboxGap));

		ImGui::PushID(own.number);

		bool unlocked = Unlocked(own.number);

		if (ImGui::Checkbox(own.name.c_str(), &unlocked))
			StageImport::Unlock(own.number, unlocked);

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Stage %d%s%s", own.number, own.listed ? "" : ", not in the picker",
				own.selectDisabled ? ", cannot be selected" : "");

		ImGui::PopID();
	}
}

void StagesPanel::DrawLighting()
{
	ImGui::SeparatorText("Lighting");

	if (ImGui::Checkbox("Stage lighting on characters", &g_settings.stageLighting))
		Settings::SaveBool("Stages", "CharacterLighting", g_settings.stageLighting);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Every stage lights the characters with its own light, imported stages too. Untick this to use "
			"plain white light with no glow instead, like the no lighting mod. No files are changed. It takes effect "
			"on the next stage the game loads.");

	StrengthSlider("Character light", &g_settings.lightStrength, kMostLight, "LightStrength", CharacterLight::IsAvailable(),
		CharacterLight::StatusText(), "How much stage light reaches the characters. Works during a match. 100% is normal, "
		"0% is plain white light with no glow.");

	StrengthSlider("Stage bloom", &g_settings.bloomStrength, kMostBloom, "BloomStrength", StageBloom::IsAvailable(),
		StageBloom::StatusText(), "How strong the stage's glow is. Works during a match. 100% is normal, 0% turns it off, "
		"above 100% makes it brighter, up to the game's limit.");
}

void StagesPanel::DrawCard(const Entry& entry)
{
	const int thumb = StageThumbs::CardIn(m_thumbs, entry.number);

	if (thumb >= 0)
	{
		ImGui::Text("thumbnail (%d)", thumb);

		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("This stage's folder has a thumbnail.png or thumbnail.dds, so that is its card. Delete it "
				"to pick a card here.");

		return;
	}

	char preview[40] = {};
	CardLabel(entry.card, m_templateCard, preview, sizeof(preview));

	Ui::SetItemWidth(kDetailComboWidth);
	ImGui::BeginDisabled(StageImport::IsBusy());

	if (ImGui::BeginCombo("##card", preview))
	{
		for (int card = StageLibrary::kTemplateCard; card <= m_lastCard; ++card)
		{
			char label[40] = {};
			CardLabel(card, m_templateCard, label, sizeof(label));

			const bool selected = card == entry.card;

			if (ImGui::Selectable(label, selected))
				StageLibrary::SetCard(entry.number, card);

			ComboNav::KeepSelectedInView(selected);
		}

		ImGui::EndCombo();
	}

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("The picture shown in the stage picker. Default uses the stage's StageSelTex, or stage 1's card.\n"
			"Cards 0 to 20 are on stage_thumb00, 21 and up on stage_thumb01, 7 per row, each 144x336. A taller "
			"stage_thumb01.dds in MBTL-IM\\Mods\\grpdat\\CSel adds rows (1024x2048 reaches card 62).\n%s",
			StageCards::StatusText());
}

void StagesPanel::DrawMusic(const Entry& entry)
{
	char preview[64] = {};
	TrackLabel(entry.music, m_tracks, preview, sizeof(preview));

	Ui::SetItemWidth(kDetailComboWidth);
	ImGui::BeginDisabled(StageImport::IsBusy());

	if (ImGui::BeginCombo("##music", preview))
	{
		for (const GameStages::Track& track : m_tracks)
		{
			char label[64] = {};
			TrackLabel(track.id, m_tracks, label, sizeof(label));

			const bool selected = track.id == entry.music;

			if (ImGui::Selectable(label, selected))
				StageLibrary::SetMusic(entry.number, track.id);

			ComboNav::KeepSelectedInView(selected);
		}

		ImGui::EndCombo();
	}

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("The battle music for this stage.");
}

void StagesPanel::DrawAdd()
{
	DrawSource();
	ImGui::Spacing();
	DrawCustom();
	ImGui::Spacing();
	DrawReplace();
}

void StagesPanel::DrawSource()
{
	ImGui::SeparatorText("From another game");

	ImGui::BeginDisabled(StageImport::IsBusy() || m_sourceDialog.IsRunning());

	if (ImGui::Button("Pick a game folder..."))
		m_sourceDialog.BeginFolder("Pick the game's install folder");

	ImGui::EndDisabled();

	UiText::Help("Supported games: UNDER NIGHT IN-BIRTH II Sys:Celes, UNDER NIGHT IN-BIRTH Exe:Late[st] and "
		"[cl-r], UNDER NIGHT IN-BIRTH Exe:Late and DENGEKI BUNKO FIGHTING CLIMAX IGNITION. The mod only reads "
		"that game's files. Nothing in MBTL is replaced.");

	if (!StageImport::IsBusy())
	{
		UiText::Muted("%s", StageImport::StatusText());
		DrawOffers();
		return;
	}

	ImGui::ProgressBar(StageImport::Progress() / kPercent, ImVec2(Ui::Scaled(kProgressWidth), 0.0f));

	if (m_queue.empty())
		UiText::Warn("%s", StageImport::StatusText());
	else
		UiText::Warn("%s (%d more queued)", StageImport::StatusText(), static_cast<int>(m_queue.size()));
}

void StagesPanel::DrawOffers()
{
	if (StageImport::OfferCount() == 0)
		return;

	if (ImGui::Button("Add all"))
	{
		for (int i = 0; i < StageImport::OfferCount(); ++i)
			Queue(i);
	}

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Installs every stage in the list with the names shown. If the picker is full, the rest are "
			"still installed but left out of the picker.");

	ImGui::SameLine();
	UiText::Muted("You can edit a name before adding it.");

	if (!ImGui::BeginTable("##stageoffers", 4, kTableFlags, ImVec2(0.0f, Ui::Scaled(kListHeight))))
		return;

	ImGui::TableSetupColumn("Folder", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(kFolderColumn));
	ImGui::TableSetupColumn("Name");
	ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(kSizeColumn));
	ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(kActionColumn));
	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableHeadersRow();

	for (int i = 0; i < StageImport::OfferCount(); ++i)
		DrawOfferRow(i);

	ImGui::EndTable();
}

void StagesPanel::DrawOfferRow(int index)
{
	const StageImport::Offer* const offer = StageImport::OfferAt(index);

	if (offer == nullptr || index >= static_cast<int>(m_rows.size()))
		return;

	ImGui::PushID(index);
	ImGui::TableNextRow();

	ImGui::TableNextColumn();
	ImGui::TextUnformatted(offer->folder.c_str());

	ImGui::TableNextColumn();
	ImGui::SetNextItemWidth(-1.0f);
	ImGui::InputText("##name", m_rows[index].name, sizeof(m_rows[index].name));

	ImGui::TableNextColumn();

	char size[32] = {};
	Megabytes(offer->bytes, size, sizeof(size));
	ImGui::TextUnformatted(size);

	ImGui::TableNextColumn();

	if (Queued(index))
		ImGui::TextDisabled("queued");
	else if (ImGui::SmallButton("Add"))
		Queue(index);

	ImGui::PopID();
}

void StagesPanel::DrawCustom()
{
	ImGui::SeparatorText("A stage folder of your own");

	ImGui::BeginDisabled(StageImport::IsBusy() || m_folderDialog.IsRunning());

	if (ImGui::Button("Import a stage folder..."))
		m_folderDialog.BeginFolder("Pick the folder with bg.fbx.bin");

	ImGui::EndDisabled();

	UiText::Help("Pick a folder with bg.fbx.bin and its textures.\n\nstage.txt (optional) can set a Name and any "
		"BgList value: camera, fog, bloom, shadows, StageSelTex and so on. Write them as a plain list or as a "
		"whole Bg_NNN = { } block. Every value is used except StageW, which always stays at the game's value so "
		"walls match online.\n\nOptional pictures, PNG or DDS:\nthumbnail: the stage select card.\nvs_background: the "
		"picture behind the characters before a match (2:1, for example 2048x1024).\nmenu_background: the main menu "
		"background (16:9, for example 1920x1080).\nWithout them the stage uses stage 1's pictures.\n\nCharaTint = 0x141414 "
		"in stage.txt draws the characters in that colour on this stage, like a dark silhouette. Offline only.");
}

void StagesPanel::DrawReplace()
{
	ImGui::SeparatorText("In place of one of the game's stages");

	const auto chosen = std::find_if(m_own.begin(), m_own.end(),
		[this](const GameStages::Own& own) { return own.number == m_replaceNumber; });

	char preview[96] = {};

	if (chosen != m_own.end())
		OwnLabel(*chosen, preview, sizeof(preview));

	Ui::SetItemWidth(kReplaceWidth);

	if (ImGui::BeginCombo("##replace", preview))
	{
		for (const GameStages::Own& own : m_own)
		{
			char label[96] = {};
			OwnLabel(own, label, sizeof(label));

			const bool selected = own.number == m_replaceNumber;

			if (ImGui::Selectable(label, selected))
				m_replaceNumber = own.number;

			ComboNav::KeepSelectedInView(selected);
		}

		ImGui::EndCombo();
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(StageImport::IsBusy() || m_replaceDialog.IsRunning() || chosen == m_own.end());

	if (ImGui::Button("Replace it with a stage folder..."))
		m_replaceDialog.BeginFolder("Pick the folder with bg.fbx.bin");

	ImGui::EndDisabled();

	UiText::Help("The stage keeps its number, card and music, so it needs no free number. A player who does not have "
		"it sees the game's stage instead of crashing.\n\nFiles go to MBTL-IM\\Mods\\bg\\bgNNN. stage.txt works the "
		"same way as above. A stage.txt alone in that folder changes the game stage's values but keeps its model.");
}

void StagesPanel::DrawHelp()
{
	ImGui::SeparatorText("Adding a stage");
	ImGui::TextWrapped("Pick the install folder of another supported game and choose its stages, or import your own "
		"stage folder. Each stage is copied to MBTL-IM\\Mods\\bg under a free stage number. Nothing is downloaded "
		"and no game file is changed.");

	ImGui::SeparatorText("How it works");
	ImGui::TextWrapped("When the game reads its stage list, the mod adds each installed stage to it, based on stage 1, "
		"and puts it in the picker. Each stage also gets a name, battle music and the versus screen background of "
		"stage 1.");

	ImGui::SeparatorText("Hidden stages");
	ImGui::TextWrapped("Stages the game has but leaves out of the picker. Tick one to add it.");

	ImGui::SeparatorText("The picker");
	ImGui::TextWrapped("The picker has a fixed number of slots, shared by the game's stages and yours. Enabled in stage "
		"select sets which installed stages use a slot. Card is the picture it shows. Battle music is the music it "
		"plays.");

	ImGui::SeparatorText("The list");
	ImGui::TextWrapped("MBTL's own stages and the ones you added, with a search box and filters. Right-click a stage "
		"for its menu. MBTL's stages can be replaced and restored but not removed.");

	ImGui::SeparatorText("Brightness, Glow and Size");
	ImGui::TextWrapped("%s", "Each one is a percentage of that stage's default, so 100% is always the stage as it comes. "
		"Brightness lights the whole stage. Glow changes only the glowing parts: lamps, flares and light beams. Size is how "
		"big the scenery is around the fight. Drag a value, use - and +, or double click it to type any number. Default puts "
		"one stage back.");

	ImGui::SeparatorText("Advanced");
	ImGui::TextWrapped("Camera, fog, shadows, bloom and smoothing of one stage, the game's stages included. Tick Advanced "
		"stage options in the mod window under Config to also move the stage you are playing on. Changes are kept in the "
		"stage's settings.ini: next to an added stage's files, or in Mods\\bg\\base for MBTL's own stages. They only change "
		"how the stage looks on your side.");

	ImGui::SeparatorText("Restarting");
	ImGui::TextWrapped("The game reads its stage list only at startup, so added, removed and renamed stages show after a "
		"restart. Colour, size and Advanced changes do not need one. Remove "
		"deletes the stage folder at once, but the game keeps the stage until you restart. Do not pick it before "
		"then.");

	ImGui::SeparatorText("Online");
	ImGui::TextWrapped("Both players need the same stages installed under the same numbers. If a player does not have "
		"the picked stage, their game crashes. A stage put in place of a game stage is safe: a player without it "
		"gets the game's stage, and the walls stay the same so the match stays in sync.");
}

void StagesPanel::DrawRestart()
{
	if (!StageImport::NeedsRestart())
		return;

	ImGui::Separator();
	UiText::Warn("The game reads its stage list only at startup. Restart the game to see your changes.");

	if (!GameRestart::CanSoftReset())
	{
		UiText::Muted("%s", GameRestart::StatusText());
		return;
	}

	ImGui::BeginDisabled(GameRestart::IsPending());

	if (ImGui::Button("Restart the game"))
		GameRestart::SoftReset();

	ImGui::EndDisabled();
}
