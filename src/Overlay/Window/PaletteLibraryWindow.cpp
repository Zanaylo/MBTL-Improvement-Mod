#include "Overlay/Window/PaletteLibraryWindow.h"

#include "Core/utils.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/ListRow.h"
#include "Overlay/Widgets/PaletteCardFace.h"
#include "Overlay/Widgets/PartnerPalettePicker.h"
#include "Overlay/Widgets/TwinPalettePicker.h"
#include "Overlay/Widgets/SubPaletteLabel.h"
#include "Overlay/WindowManager.h"
#include "Palette/BasePals.h"
#include "Palette/CharacterFaces.h"
#include "Palette/Characters.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteControl.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PaletteOrder.h"
#include "Palette/PaletteOwner.h"
#include "Palette/PaletteRemoval.h"
#include "Palette/PaletteSearch.h"
#include "Palette/StockPalettes.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>

namespace {

constexpr float kScreenShare = 0.85f;
constexpr float kWidest = 1600.0f;
constexpr float kTallest = 950.0f;
constexpr float kSmallestWidth = 780.0f;
constexpr float kSmallestHeight = 480.0f;
constexpr float kCharListWidth = 250.0f;
constexpr float kCharThumbWidth = 56.0f;
constexpr float kCharThumbHeight = 42.0f;
constexpr float kMinTextWidth = 100.0f;
constexpr float kDetailsShare = 0.50f;
constexpr float kMinDetailsWidth = 340.0f;
constexpr float kMaxDetailsWidth = 540.0f;
constexpr float kFilterWidth = 200.0f;
constexpr float kPackFilterWidth = 170.0f;
constexpr float kOrderWidth = 155.0f;
constexpr float kWornBorder = 2.0f;

constexpr const char* kDeletePopup = "###deletepalette";
constexpr const char* kAddToPackPopup = "##addtopack";
constexpr const char* kNewPackPopup = "###newlocalpack";
constexpr const char* kHelpPopup = "###palettehelp";
constexpr float kHelpWidth = 640.0f;
constexpr float kHelpHeight = 520.0f;
constexpr int kListedPicks = 12;

constexpr ImU32 kWornOutline = IM_COL32(0x66, 0xdd, 0x88, 255);
const ImVec4 kPlayingAccent(0.43f, 0.91f, 0.72f, 1.0f);

std::vector<PaletteCatalog::Folder> AllFolders()
{
	std::vector<PaletteCatalog::Folder> folders;

	for (int chara = 0; chara < Characters::kCount; ++chara)
		folders.push_back({ chara, Characters::Name(chara), PaletteLibrary::FolderFor(chara) });

	return folders;
}

void OpenPaletteEditor()
{
	WindowContainer* const container = WindowManager::GetInstance().GetContainer();
	IWindow* const editor = container != nullptr ? container->GetWindow(WindowType_Palette) : nullptr;

	if (editor != nullptr)
		editor->Open();
}

void SeatLabel(const char* verb, int seat, char* out, size_t size)
{
	const char* const partner = PaletteOwner::MemberOf(seat) > 0 ? " partner" : "";
	sprintf_s(out, size, "%s on P%d%s", verb, PaletteOwner::SideOf(seat) + 1, partner);
}

}

PaletteLibraryWindow::PaletteLibraryWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
	, m_scanJob("palette library")
{
}

void PaletteLibraryWindow::BeforeDraw()
{
	const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
	const float width = (std::min)(screen.x * kScreenShare, Ui::Scaled(kWidest));
	const float height = (std::min)(screen.y * kScreenShare, Ui::Scaled(kTallest));

	ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(Ui::Scaled(kSmallestWidth, kSmallestHeight), ImVec2(FLT_MAX, FLT_MAX));
}

void PaletteLibraryWindow::OnClosed()
{
	m_wantsScan = false;
	m_scanStarted = false;

	m_thumbnails.Release();
	m_charaArt.Release();
	m_online.Release();
	m_packPublisher.Release();

	m_selectedCharacter = nullptr;
	m_selected = nullptr;
	m_picks.Clear();

	m_characters.clear();
	m_characters.shrink_to_fit();
	m_matches.clear();
	m_matches.shrink_to_fit();
}

void PaletteLibraryWindow::StartScan()
{
	std::vector<PaletteCatalog::Folder> folders = AllFolders();

	m_wantsScan = true;

	m_scanStarted = m_scanJob.Start([this, folders = std::move(folders)]()
	{
		std::vector<PaletteCatalog::Character> characters = PaletteCatalog::Read(folders);

		if (!m_wantsScan)
			return false;

		m_scanned = std::move(characters);
		return true;
	});
}

void PaletteLibraryWindow::TakeScan()
{
	if (!m_scanJob.ConsumeFinished())
		return;

	m_thumbnails.ForgetPalettes();

	m_characters = std::move(m_scanned);
	m_scanned.clear();

	SortAllCharacters();
	EnsureActiveCharacter();
}

void PaletteLibraryWindow::SortAllCharacters()
{
	for (PaletteCatalog::Character& character : m_characters)
		SortCharacter(character);

	FindSelected();
}

void PaletteLibraryWindow::EnsureActiveCharacter()
{
	if (m_characters.empty())
	{
		m_activeChara = -1;
		return;
	}

	const PaletteCatalog::Character* const current = ActiveCharacter();

	if (current != nullptr && IsListed(*current))
		return;

	for (int seat = 0; seat < kSeats; ++seat)
	{
		if (m_wornChara[seat] < 0)
			continue;

		for (const PaletteCatalog::Character& character : m_characters)
		{
			if (character.chara == m_wornChara[seat] && IsListed(character))
			{
				m_activeChara = character.chara;
				return;
			}
		}
	}

	for (const PaletteCatalog::Character& character : m_characters)
	{
		if (CountMatches(character) > 0 && IsListed(character))
		{
			m_activeChara = character.chara;
			return;
		}
	}

	const auto listed = std::find_if(m_characters.begin(), m_characters.end(),
		[this](const PaletteCatalog::Character& character) { return IsListed(character); });

	m_activeChara = listed != m_characters.end() ? listed->chara : -1;
}

void PaletteLibraryWindow::ClearSelection()
{
	m_selectedChara = -1;
	m_selectedFile.clear();
	m_selectedCharacter = nullptr;
	m_selected = nullptr;
}

void PaletteLibraryWindow::FindSelected()
{
	m_selectedCharacter = nullptr;
	m_selected = nullptr;

	for (const PaletteCatalog::Character& character : m_characters)
	{
		if (character.chara != m_selectedChara)
			continue;

		for (const PaletteCatalog::Palette& palette : character.palettes)
		{
			if (palette.file != m_selectedFile)
				continue;

			m_selectedCharacter = &character;
			m_selected = &palette;
			return;
		}
	}
}

const PaletteCatalog::Character* PaletteLibraryWindow::Find(int chara) const
{
	for (const PaletteCatalog::Character& character : m_characters)
	{
		if (character.chara == chara)
			return &character;
	}

	return nullptr;
}

const PaletteCatalog::Character* PaletteLibraryWindow::ActiveCharacter() const
{
	return Find(m_activeChara);
}

const PaletteCatalog::Character* PaletteLibraryWindow::ShownCharacter() const
{
	const PaletteCatalog::Character* const partner = m_showPartner ? Find(Characters::PartnerOf(m_activeChara)) : nullptr;
	return partner != nullptr ? partner : ActiveCharacter();
}

bool PaletteLibraryWindow::MatchesFilters(const PaletteCatalog::Character& character,
	const PaletteCatalog::Palette& palette) const
{
	if (m_activePack >= 0 && !PaletteLocalPacks::Contains(m_activePack, character.chara, palette.file))
		return false;

	if (m_filter[0] == '\0')
		return true;

	return PaletteSearch::Matches(character.name.c_str(), m_filter) ||
		PaletteSearch::Matches(palette.title.c_str(), m_filter);
}

int PaletteLibraryWindow::CountMatches(const PaletteCatalog::Character& character) const
{
	int count = 0;

	for (const PaletteCatalog::Palette& palette : character.palettes)
	{
		if (MatchesFilters(character, palette))
			++count;
	}

	return count;
}

bool PaletteLibraryWindow::IsListed(const PaletteCatalog::Character& character) const
{
	if (Characters::MainOf(character.chara) >= 0)
		return false;

	if (CountMatches(character) > 0)
		return true;

	const PaletteCatalog::Character* const partner = Find(Characters::PartnerOf(character.chara));

	if (partner != nullptr && CountMatches(*partner) > 0)
		return true;

	return m_activePack < 0 && Characters::InLibrary(character.chara) &&
		PaletteSearch::Matches(character.name.c_str(), m_filter);
}

void PaletteLibraryWindow::CollectMatches(const PaletteCatalog::Character& character)
{
	m_matches.clear();

	for (const PaletteCatalog::Palette& palette : character.palettes)
	{
		if (MatchesFilters(character, palette))
			m_matches.push_back(&palette);
	}
}

std::vector<PaletteLocalPacks::Item> PaletteLibraryWindow::CurrentPackTargets() const
{
	std::vector<PaletteLocalPacks::Item> targets;

	if (m_picks.Count() > 1 && m_picksChara >= 0)
	{
		for (const PaletteCatalog::Character& character : m_characters)
		{
			if (character.chara != m_picksChara)
				continue;

			for (const PaletteCatalog::Palette& palette : character.palettes)
			{
				if (m_picks.Contains(palette.file))
					targets.push_back({ character.chara, palette.file });
			}

			return targets;
		}
	}

	if (m_selected != nullptr && m_selectedCharacter != nullptr)
		targets.push_back({ m_selectedCharacter->chara, m_selected->file });

	return targets;
}

void PaletteLibraryWindow::Draw()
{
	const bool onlineChanged = m_online.TakeLibraryChange();
	const bool packChanged = m_packPublisher.TakeLibraryChange();

	if (onlineChanged || packChanged)
	{
		PaletteLibrary::Forget();
		m_scanStarted = false;
	}

	if (!m_scanStarted && !m_scanJob.IsBusy())
		StartScan();

	if (m_activePack >= PaletteLocalPacks::Count())
		m_activePack = -1;

	TakeScan();
	ReadWorn();
	EnsureActiveCharacter();

	if (!ImGui::BeginTabBar("##palettelibrary"))
		return;

	if (ImGui::BeginTabItem("My palettes"))
	{
		DrawLocalTab();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem("Online"))
	{
		m_online.Draw(m_wornChara[0] >= 0 ? m_wornChara[0] : m_activeChara, m_characters);
		ImGui::EndTabItem();
	}

	if (ImGui::TabItemButton("Help", ImGuiTabItemFlags_Trailing | ImGuiTabItemFlags_NoTooltip))
		m_openHelp = true;

	ImGui::EndTabBar();
	DrawHelpPopup();
}

void PaletteLibraryWindow::DrawHelpPopup()
{
	if (m_openHelp)
	{
		ImGui::OpenPopup(kHelpPopup);
		m_openHelp = false;
	}

	const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
	const float width = (std::min)(screen.x * 0.85f, Ui::Scaled(kHelpWidth));
	const float height = (std::min)(screen.y * 0.85f, Ui::Scaled(kHelpHeight));

	ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Appearing);
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

	const std::string title = std::string("Palette library help") + kHelpPopup;
	bool open = true;

	if (!ImGui::BeginPopupModal(title.c_str(), &open, 0))
		return;

	const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

	if (ImGui::BeginChild("##palettehelpbody", ImVec2(0.0f, -footerHeight), ImGuiChildFlags_None))
	{
		ImGui::SeparatorText("My palettes");
		UiText::Muted("%s", "Pick a character on the left to view its saved .pal files. Click a card to preview it, "
			"or wear it on a character in the match.");
		ImGui::Spacing();
		UiText::Muted("%s", "Hold Shift or Ctrl while clicking cards to select several palettes at once. "
			"Right-click a card for quick actions.");
		ImGui::Spacing();
		UiText::Muted("%s", "Mario and the Sister share one row. Each Mario palette keeps its own Sister colours: pick them "
			"under the palette's name.");
		ImGui::Spacing();
		UiText::Muted("%s", "Hisui and Kohaku palettes can be matched: pick the other maid's palette under the palette's "
			"name. Playing Hisui & Kohaku then wears both together.");

		ImGui::Spacing();
		ImGui::SeparatorText("Local packs");
		UiText::Muted("%s", "Use the pack filter in the toolbar to show only palettes from a saved pack. "
			"Click Add to pack or right-click a card to add or remove palettes from your local packs.");
		ImGui::Spacing();
		UiText::Muted("%s", "Online packs you download are also saved as local packs automatically.");

		ImGui::Spacing();
		ImGui::SeparatorText("Publishing");
		UiText::Muted("%s", "Publish online shares the selected palette(s) individually in the Online tab.");
		ImGui::Spacing();
		UiText::Muted("%s", "A Mario palette needs a Sister palette before it can be published. Both go online together.");
		ImGui::Spacing();
		UiText::Muted("%s", "A matched Hisui or Kohaku palette can take the other one along when you publish it. In a pack, "
			"select both to keep them matched.");
		ImGui::Spacing();
		UiText::Muted("%s", "Publishing a palette someone else made? Put the original author in Credits when you publish.");
		ImGui::Spacing();
		UiText::Muted("%s", "Publish a pack... opens the pack builder. Load a saved local pack or choose individual "
			"palettes across characters, save the selection locally if needed, and publish up to 500 palettes together.");

		ImGui::Spacing();
		ImGui::SeparatorText("Online library");
		UiText::Muted("%s", "Browse Newest, Popular, Popular, all characters, Packs, or Me. "
			"Me lists every palette you have uploaded across all characters; click a character on the left to filter, "
			"or All characters to show them all again.");
		ImGui::Spacing();
		UiText::Muted("%s", "Inside a pack, click any palette card and press Download to save only that colour, "
			"or press Download pack to save the entire pack.");
		ImGui::Spacing();
		UiText::Muted("%s", "Only the uploader and admins can update or delete an online palette or pack. "
			"Deleting a palette refunds its daily upload slot.");
	}

	ImGui::EndChild();
	ImGui::Separator();

	if (ImGui::Button("Open palettes folder"))
		OpenInShell(GetModRootPath("Palettes"));

	ImGui::SameLine();

	if (ImGui::Button("Close"))
		ImGui::CloseCurrentPopup();

	ImGui::EndPopup();
}

void PaletteLibraryWindow::DrawLocalTab()
{
	m_thumbnails.BeginFrame();
	m_charaArt.BeginFrame();

	DrawToolbar();
	ImGui::Spacing();

	const float height = ImGui::GetContentRegionAvail().y;

	DrawCharacterList(Ui::Scaled(kCharListWidth), height);
	ImGui::SameLine();
	DrawRightPane(height);

	DrawDeleteConfirm();
	DrawAddToPackPopup();
	DrawNewPackPopup();
}

void PaletteLibraryWindow::DrawDeleteConfirm()
{
	if (m_deleteRequested)
	{
		ImGui::OpenPopup(kDeletePopup);
		m_deleteRequested = false;
		m_deleteFailed = false;
	}

	const std::string title = std::string("Delete palette") + kDeletePopup;

	if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		return;

	ImGui::TextUnformatted(Formatted("Delete \"%s\"? It goes to the Recycle Bin.", m_deleteTitle.c_str()).c_str());

	if (m_deleteFailed)
		UiText::Warn("%s", "The palette could not be moved to the Recycle Bin.");

	ImGui::Spacing();

	if (ImGui::Button("Delete"))
		ConfirmDelete();

	ImGui::SameLine();

	if (ImGui::Button("Cancel"))
		ImGui::CloseCurrentPopup();

	ImGui::EndPopup();
}

void PaletteLibraryWindow::ConfirmDelete()
{
	if (!PaletteRemoval::Remove(m_deleteChara, m_deleteFile))
	{
		m_deleteFailed = true;
		return;
	}

	if (m_selectedChara == m_deleteChara && _stricmp(m_selectedFile.c_str(), m_deleteFile.c_str()) == 0)
	{
		m_selectedFile.clear();
		m_selected = nullptr;
		m_selectedCharacter = nullptr;
	}

	m_picks.Remove(m_deleteFile);
	PaletteLocalPacks::RemoveFileFromAll(m_deleteChara, m_deleteFile);
	PaletteLibrary::Forget();
	m_scanStarted = false;
	ImGui::CloseCurrentPopup();
}

void PaletteLibraryWindow::PickCard(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette,
	int index, bool shift, bool ctrl)
{
	if (m_picksChara != character.chara)
	{
		m_picks.Clear();
		m_picksChara = character.chara;
	}

	std::vector<std::string> order;
	order.reserve(m_matches.size());

	for (const PaletteCatalog::Palette* match : m_matches)
		order.push_back(match->file);

	m_picks.Click(order, index, shift, ctrl);

	m_selectedChara = character.chara;
	m_selectedFile = palette.file;
	m_selectedCharacter = &character;
	m_selected = &palette;
}

bool PaletteLibraryWindow::IsPicked(int chara, const std::string& file) const
{
	return m_picksChara == chara && m_picks.Contains(file);
}

void PaletteLibraryWindow::DrawPickedDetails(const PaletteCatalog::Character& character)
{
	std::vector<OnlinePalettesView::LocalPalette> picked;

	for (const PaletteCatalog::Palette& palette : character.palettes)
	{
		if (m_picks.Contains(palette.file))
			picked.push_back({ palette.file, palette.title, palette.info.creator, palette.companionTitle });
	}

	ImGui::TextDisabled("%s", character.name.c_str());
	ImGui::TextUnformatted(Formatted("%d palettes selected", static_cast<int>(picked.size())).c_str());
	ImGui::TextDisabled("%s", "Ctrl+click adds or removes one. Shift+click selects a range.");
	ImGui::Spacing();

	const int listed = (std::min)(static_cast<int>(picked.size()), kListedPicks);

	for (int i = 0; i < listed; ++i)
		ImGui::BulletText("%s", picked[i].title.c_str());

	if (static_cast<int>(picked.size()) > listed)
		ImGui::TextDisabled("%s", Formatted("and %d more", static_cast<int>(picked.size()) - listed).c_str());

	ImGui::Spacing();

	if (!Characters::InLibrary(character.chara))
		return;

	if (ImGui::Button("Add to pack"))
		m_openAddToPack = true;

	ImGui::Spacing();
	m_online.DrawPublishButton(character.chara, picked);
}

void PaletteLibraryWindow::DrawPackControls()
{
	const PaletteLocalPacks::Pack* const active = PaletteLocalPacks::At(m_activePack);
	const std::string preview = active != nullptr
		? active->name + " (" + std::to_string(PaletteLocalPacks::CountExisting(m_activePack, m_characters)) + ")"
		: std::string("All packs");

	Ui::SetItemWidth(kPackFilterWidth);

	if (ImGui::BeginCombo("##localpackfilter", preview.c_str()))
	{
		if (ImGui::Selectable("All packs", m_activePack < 0))
		{
			m_activePack = -1;
			m_picks.Clear();
		}

		for (int i = 0; i < PaletteLocalPacks::Count(); ++i)
		{
			const PaletteLocalPacks::Pack* const pack = PaletteLocalPacks::At(i);
			const std::string label = pack->name + " (" +
				std::to_string(PaletteLocalPacks::CountExisting(i, m_characters)) + ")";
			const bool selected = i == m_activePack;

			ImGui::PushID(i);

			if (ImGui::Selectable(label.c_str(), selected))
			{
				m_activePack = i;
				m_picks.Clear();
			}

			if (selected)
				ImGui::SetItemDefaultFocus();

			ImGui::PopID();
		}

		ImGui::Separator();

		if (ImGui::Selectable("New pack..."))
		{
			m_newPackName[0] = '\0';
			m_openNewPack = true;
		}

		if (m_activePack >= 0 && ImGui::Selectable("Delete current pack"))
		{
			PaletteLocalPacks::RemovePack(m_activePack);
			m_activePack = -1;
			m_picks.Clear();
		}

		ImGui::EndCombo();
	}

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", "Filters your palettes by a saved local pack.");

	ImGui::SameLine();

	const bool hasTargets = !CurrentPackTargets().empty();
	ImGui::BeginDisabled(!hasTargets);

	if (ImGui::Button("Add to pack"))
		m_openAddToPack = true;

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("%s", "Adds or removes the selected palette(s) from your local packs.");
}

void PaletteLibraryWindow::DrawAddToPackPopup()
{
	if (m_openAddToPack)
	{
		m_newPackName[0] = '\0';
		ImGui::OpenPopup(kAddToPackPopup);
		m_openAddToPack = false;
	}

	if (!ImGui::BeginPopup(kAddToPackPopup))
		return;

	const std::vector<PaletteLocalPacks::Item> targets = CurrentPackTargets();

	if (targets.empty())
	{
		ImGui::TextDisabled("%s", "Pick a palette first.");
		ImGui::EndPopup();
		return;
	}

	const int total = static_cast<int>(targets.size());
	ImGui::TextDisabled("%s", total == 1
		? "Add this palette to a pack"
		: Formatted("Add %d palettes to a pack", total).c_str());
	ImGui::Separator();

	if (PaletteLocalPacks::Count() == 0)
	{
		ImGui::TextDisabled("%s", "No local packs yet.");
	}
	else
	{
		for (int i = 0; i < PaletteLocalPacks::Count(); ++i)
		{
			const PaletteLocalPacks::Pack* const pack = PaletteLocalPacks::At(i);
			int present = 0;

			for (const PaletteLocalPacks::Item& item : targets)
			{
				if (PaletteLocalPacks::Contains(i, item.chara, item.file))
					++present;
			}

			const bool allIn = present == total;
			const bool mixed = present > 0 && present < total;

			ImGui::PushID(i);

			if (mixed)
				ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, true);

			bool checked = allIn;
			const std::string label = pack->name + " (" +
				std::to_string(PaletteLocalPacks::CountExisting(i, m_characters)) + ")";

			if (ImGui::Checkbox(label.c_str(), &checked))
			{
				if (checked)
					PaletteLocalPacks::AddItems(i, targets);
				else
					PaletteLocalPacks::RemoveItems(i, targets);
			}

			if (mixed)
				ImGui::PopItemFlag();

			ImGui::PopID();
		}
	}

	ImGui::Separator();
	Ui::SetItemWidth(170.0f);
	const bool enter = ImGui::InputTextWithHint("##newpackinline", "New pack name", m_newPackName,
		sizeof(m_newPackName), ImGuiInputTextFlags_EnterReturnsTrue);

	ImGui::SameLine();
	ImGui::BeginDisabled(m_newPackName[0] == '\0');

	if (ImGui::Button("Create") || (enter && m_newPackName[0] != '\0'))
	{
		const int created = PaletteLocalPacks::CreateOrGet(m_newPackName);

		if (created >= 0)
			PaletteLocalPacks::AddItems(created, targets);

		m_newPackName[0] = '\0';
	}

	ImGui::EndDisabled();
	ImGui::EndPopup();
}

void PaletteLibraryWindow::DrawNewPackPopup()
{
	if (m_openNewPack)
	{
		ImGui::OpenPopup(kNewPackPopup);
		m_openNewPack = false;
	}

	const std::string title = std::string("New pack") + kNewPackPopup;

	if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		return;

	ImGui::TextUnformatted("Pack name");
	Ui::SetItemWidth(260.0f);
	const bool enter = ImGui::InputText("##newpackmodal", m_newPackName, sizeof(m_newPackName),
		ImGuiInputTextFlags_EnterReturnsTrue);

	ImGui::Spacing();
	ImGui::BeginDisabled(m_newPackName[0] == '\0');

	if (ImGui::Button("Create") || (enter && m_newPackName[0] != '\0'))
	{
		const int created = PaletteLocalPacks::CreateOrGet(m_newPackName);

		if (created >= 0)
			m_activePack = created;

		m_newPackName[0] = '\0';
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndDisabled();
	ImGui::SameLine();

	if (ImGui::Button("Cancel"))
		ImGui::CloseCurrentPopup();

	ImGui::EndPopup();
}

void PaletteLibraryWindow::DrawCharacterList(float width, float height)
{
	if (ImGui::BeginChild("##palchars", ImVec2(width, height), ImGuiChildFlags_Borders))
	{
		if (m_characters.empty())
		{
			ImGui::TextWrapped("%s", "Reading the palettes folder...");
		}
		else
		{
			const ImGuiStyle& style = ImGui::GetStyle();
			const float thumb = Ui::Scaled(kCharThumbWidth);
			const float textWidth = (std::max)(Ui::Scaled(kMinTextWidth),
				ImGui::GetContentRegionAvail().x - thumb - style.ItemSpacing.x);

			bool anyShown = false;

			for (const PaletteCatalog::Character& character : m_characters)
			{
				if (!IsListed(character))
					continue;

				DrawCharacterRow(character, CountMatches(character), textWidth);
				anyShown = true;
			}

			if (!anyShown)
				ImGui::TextWrapped("%s", "No palettes match the current filter.");
		}
	}

	ImGui::EndChild();
}

void PaletteLibraryWindow::DrawRightPane(float height)
{
	const float avail = ImGui::GetContentRegionAvail().x;
	const float spacing = ImGui::GetStyle().ItemSpacing.x;
	const float detailsWidth = (std::min)(Ui::Scaled(kMaxDetailsWidth),
		(std::max)(Ui::Scaled(kMinDetailsWidth), avail * kDetailsShare));
	const float cardsWidth = (std::max)(Ui::Scaled(PaletteCardFace::kCardWidth + 24.0f), avail - detailsWidth - spacing);

	if (ImGui::BeginChild("##palcards", ImVec2(cardsWidth, height), ImGuiChildFlags_Borders))
	{
		const PaletteCatalog::Character* const active = ShownCharacter();

		if (active == nullptr)
		{
			ImGui::TextDisabled("%s", m_activePack >= 0
				? "This pack has no palettes yet. Use Add to pack to add some."
				: "Pick a character on the left.");
		}
		else
		{
			DrawMemberPicker();
			CollectMatches(*active);

			const bool selectedVisible = m_selected != nullptr && m_selectedChara == active->chara &&
				std::find(m_matches.begin(), m_matches.end(), m_selected) != m_matches.end();

			if (!selectedVisible && !m_matches.empty())
			{
				m_selectedChara = active->chara;
				m_selectedFile = m_matches.front()->file;
				m_selectedCharacter = active;
				m_selected = m_matches.front();
			}

			ImGui::TextUnformatted(active->name.c_str());
			ImGui::SameLine();
			ImGui::TextDisabled("(%d)", static_cast<int>(m_matches.size()));
			ImGui::Separator();

			if (m_matches.empty())
			{
				ClearSelection();
				ImGui::TextWrapped("No palettes for %s yet. Save one in the palette editor, or download one in the "
					"Online tab.", active->name.c_str());
			}

			ImGui::PushID(active->chara);
			DrawCards(*active);
			ImGui::PopID();
		}
	}

	ImGui::EndChild();
	ImGui::SameLine();

	if (ImGui::BeginChild("##paldetails", ImVec2(0.0f, height), ImGuiChildFlags_Borders))
		DrawDetails();

	ImGui::EndChild();
}

void PaletteLibraryWindow::DrawMemberPicker()
{
	const int partner = Characters::PartnerOf(m_activeChara);

	if (partner < 0)
		return;

	if (ImGui::RadioButton(Characters::Name(m_activeChara), !m_showPartner))
		m_showPartner = false;

	ImGui::SameLine();

	if (ImGui::RadioButton(Characters::Name(partner), m_showPartner))
		m_showPartner = true;
}

void PaletteLibraryWindow::DrawCards(const PaletteCatalog::Character& character)
{
	const ImGuiStyle& style = ImGui::GetStyle();

	const ImVec2 cell = PaletteCardFace::CellSize();
	const float width = cell.x;
	const float height = cell.y;

	const float available = ImGui::GetContentRegionAvail().x;
	const int fits = static_cast<int>((available + style.ItemSpacing.x) / (width + style.ItemSpacing.x));
	const int columns = fits > 0 ? fits : 1;
	const int count = static_cast<int>(m_matches.size());

	for (int first = 0; first < count; first += columns)
	{
		const ImVec2 start = ImGui::GetCursorScreenPos();

		if (!ImGui::IsRectVisible(start, ImVec2(start.x + available, start.y + height)))
		{
			ImGui::Dummy(ImVec2(1.0f, height));
			continue;
		}

		DrawRow(character, first, first + columns < count ? first + columns : count, cell);
	}
}

void PaletteLibraryWindow::DrawRow(const PaletteCatalog::Character& character, int first, int end, const ImVec2& cell)
{
	for (int index = first; index < end; ++index)
	{
		if (index > first)
			ImGui::SameLine();

		ImGui::PushID(index);
		DrawCard(character, *m_matches[index], cell, index);
		ImGui::PopID();
	}
}

void PaletteLibraryWindow::SortCharacter(PaletteCatalog::Character& character) const
{
	const PaletteOrder::Order order = PaletteOrder::Current();

	std::stable_sort(character.palettes.begin(), character.palettes.end(),
		[order](const PaletteCatalog::Palette& a, const PaletteCatalog::Palette& b)
	{
		return PaletteOrder::Before(order, a.file.c_str(), a.created, b.file.c_str(), b.created);
	});
}

void PaletteLibraryWindow::ReadWorn()
{
	for (int seat = 0; seat < kSeats; ++seat)
	{
		m_wornChara[seat] = PaletteOwner::CharaNumber(seat);
		m_wornFile[seat] = PaletteChoice::WornFile(seat);
	}
}

bool PaletteLibraryWindow::IsWorn(int chara, const char* file) const
{
	for (int seat = 0; seat < kSeats; ++seat)
	{
		if (m_wornChara[seat] == chara && _stricmp(m_wornFile[seat], file) == 0)
			return true;
	}

	return false;
}

std::string PaletteLibraryWindow::SidesOf(int chara) const
{
	std::string sides;

	for (int side = 0; side < PaletteOwner::kSides; ++side)
	{
		const bool here = m_wornChara[PaletteOwner::SeatOf(side, 0)] == chara ||
			m_wornChara[PaletteOwner::SeatOf(side, 1)] == chara;

		if (here)
			sides += Formatted("%sP%d", sides.empty() ? "" : "/", side + 1);
	}

	return sides;
}

void PaletteLibraryWindow::DrawOrderPicker()
{
	using PaletteOrder::Order;

	struct Choice
	{
		Order order;
		const char* label;
	};

	constexpr Choice kChoices[] = {
		{ Order::OldestFirst, "Oldest first" },
		{ Order::NewestFirst, "Newest first" },
		{ Order::ByName, "By name" },
	};

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("Order");
	ImGui::SameLine();
	Ui::SetItemWidth(kOrderWidth);

	if (!ImGui::BeginCombo("##order", kChoices[static_cast<int>(PaletteOrder::Current())].label))
		return;

	for (const Choice& choice : kChoices)
	{
		const bool selected = choice.order == PaletteOrder::Current();

		if (ImGui::Selectable(choice.label, selected))
		{
			PaletteOrder::Choose(choice.order);
			SortAllCharacters();
		}

		if (selected)
			ImGui::SetItemDefaultFocus();
	}

	ImGui::EndCombo();
}

void PaletteLibraryWindow::DrawToolbar()
{
	Ui::SetItemWidth(kFilterWidth);
	ImGui::InputTextWithHint("##filter", "Search palettes or characters", m_filter, sizeof(m_filter));

	ImGui::SameLine();
	DrawPackControls();

	ImGui::SameLine();
	DrawOrderPicker();

	ImGui::SameLine();
	ImGui::BeginDisabled(m_scanJob.IsBusy());

	if (ImGui::Button("Rescan"))
	{
		PaletteLibrary::Forget();
		StartScan();
	}

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", "Reads the palettes folder again, for palettes added while the game runs.");

	ImGui::SameLine();
	m_packPublisher.DrawButton(m_characters, m_thumbnails, m_charaArt, m_activePack);
}

void PaletteLibraryWindow::DrawCharacterRow(const PaletteCatalog::Character& character, int matchingCount, float textWidth)
{
	const ImVec2 thumb = Ui::Scaled(kCharThumbWidth, kCharThumbHeight);
	const bool selected = character.chara == m_activeChara;
	const std::string sides = SidesOf(character.chara);

	ImGui::PushID(character.chara);

	if (ListRow::Begin(selected, thumb.y))
	{
		m_activeChara = character.chara;
		m_showPartner = false;
		m_picks.Clear();

		if (m_selectedChara != character.chara && !character.palettes.empty())
		{
			m_selectedChara = character.chara;
			m_selectedFile = character.palettes.front().file;
			FindSelected();
		}
	}

	m_charaArt.DrawFile(CharacterFaces::PathOf(character.chara), character.name, thumb);
	ImGui::SameLine();

	ImGui::BeginGroup();

	if (!sides.empty())
		ImGui::PushStyleColor(ImGuiCol_Text, kPlayingAccent);

	ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textWidth);
	ImGui::TextUnformatted(character.name.c_str());
	ImGui::PopTextWrapPos();

	if (!sides.empty())
		ImGui::PopStyleColor();

	const int total = static_cast<int>(character.palettes.size());
	const std::string detail = matchingCount == total
		? Formatted("%d palette(s)", total)
		: Formatted("%d of %d", matchingCount, total);

	if (sides.empty())
		ImGui::TextDisabled("%s", detail.c_str());
	else
		ImGui::TextDisabled("%s, %s", detail.c_str(), sides.c_str());

	ImGui::EndGroup();
	ImGui::PopID();
}

void PaletteLibraryWindow::DrawCard(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette,
	const ImVec2& cell, int index)
{
	const ImVec2 corner = ImGui::GetCursorScreenPos();
	const ImGuiIO& io = ImGui::GetIO();

	if (ImGui::InvisibleButton("card", cell))
		PickCard(character, palette, index, io.KeyShift, io.KeyCtrl);

	const bool hovered = ImGui::IsItemHovered();

	if (hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
	{
		if (!IsPicked(character.chara, palette.file))
			PickCard(character, palette, index, false, false);

		ImGui::OpenPopup(ListRow::kMenu);
	}

	DrawCardMenu(character, palette);

	if (hovered)
	{
		ImGui::BeginTooltip();
		ImGui::TextUnformatted(palette.title.c_str());
		ImGui::TextDisabled("%s", "Ctrl+click or Shift+click to select several");
		ImGui::EndTooltip();
	}

	const bool selected = m_selected == &palette || (m_picks.Count() > 1 && IsPicked(character.chara, palette.file));
	ImDrawList* const draw = ImGui::GetWindowDrawList();
	const ImGuiCol highlight = selected ? ImGuiCol_Header
		: hovered ? ImGuiCol_HeaderHovered : PaletteCardFace::kNoHighlight;

	const PaletteCardFace::Picture picture = PaletteCardFace::Draw(draw, m_thumbnails, character.chara,
		palette.pages[0].data(), palette.title.c_str(), corner, cell, highlight);

	if (IsWorn(character.chara, palette.file.c_str()))
		draw->AddRect(picture.corner, picture.end, kWornOutline, 0.0f, kWornBorder);
}

void PaletteLibraryWindow::DrawCardMenu(const PaletteCatalog::Character& character,
	const PaletteCatalog::Palette& palette)
{
	if (!ImGui::BeginPopup(ListRow::kMenu))
		return;

	bool any = false;

	for (int seat = 0; seat < kSeats; ++seat)
	{
		if (m_wornChara[seat] != character.chara)
			continue;

		any = true;
		const bool canEdit = PaletteControl::CanEdit(seat);
		char label[48] = {};

		SeatLabel("Wear", seat, label, sizeof(label));
		if (ImGui::MenuItem(label, nullptr, false, canEdit))
			PaletteChoice::Wear(seat, palette.file.c_str());

		SeatLabel("Edit", seat, label, sizeof(label));
		if (ImGui::MenuItem(label, nullptr, false, canEdit) && PaletteChoice::Wear(seat, palette.file.c_str()))
			OpenPaletteEditor();
	}

	if (!any)
		ImGui::MenuItem("This character is not in the match.", nullptr, false, false);

	ImGui::Separator();

	if (Characters::InLibrary(character.chara) && ImGui::MenuItem("Add to pack..."))
		m_openAddToPack = true;

	if (m_activePack >= 0 && ImGui::MenuItem("Remove from pack"))
		PaletteLocalPacks::RemoveItems(m_activePack, CurrentPackTargets());

	ImGui::Separator();

	if (ImGui::MenuItem("Delete palette..."))
	{
		m_deleteChara = character.chara;
		m_deleteFile = palette.file;
		m_deleteTitle = palette.title;
		m_deleteRequested = true;
	}

	ImGui::EndPopup();
}

void PaletteLibraryWindow::DrawPreview(const PaletteCatalog::Character& character,
	const PaletteCatalog::Palette& palette)
{
	const auto canShow = [&character, &palette](int sub)
	{
		return !palette.pages[sub].empty() && BasePals::Has(character.chara, sub);
	};

	if (!canShow(m_previewSub))
		m_previewSub = 0;

	bool first = true;

	for (int sub = 0; sub < PaletteFile::kSubPalettes && (palette.subMask >> 1) != 0; ++sub)
	{
		if (!canShow(sub))
			continue;

		if (!first)
			ImGui::SameLine();

		first = false;

		if (ImGui::RadioButton(SubPaletteLabel::Of(sub), m_previewSub == sub))
			m_previewSub = sub;
	}

	if (!BasePals::Has(character.chara, m_previewSub))
	{
		ImGui::TextDisabled("%s", "There is no picture for this character.");
		return;
	}

	if (!m_thumbnails.DrawSheet(character.chara, palette.pages[m_previewSub].data(),
		ImGui::GetContentRegionAvail().x, m_previewSub))
	{
		ImGui::TextDisabled("%s", "Reading the picture...");
	}
}

void PaletteLibraryWindow::DrawPartnerPreview(const PaletteCatalog::Character& character,
	const PaletteCatalog::Palette& palette)
{
	const PaletteCatalog::Character* const twin = Find(Characters::TwinOf(character.chara));

	if (twin != nullptr)
		TwinPalettePicker::Draw(character.chara, palette.file, *twin);

	const int partner = Characters::PartnerOf(character.chara);

	if (partner < 0)
	{
		DrawPreview(character, palette);
		return;
	}

	std::string title = palette.companionTitle;

	if (PartnerPalettePicker::Draw(character.chara, palette.file, title))
	{
		m_previewPartner = true;
		m_scanStarted = false;
	}

	if (palette.companion.empty())
	{
		DrawPreview(character, palette);
		return;
	}

	if (ImGui::RadioButton(character.name.c_str(), !m_previewPartner))
		m_previewPartner = false;

	ImGui::SameLine();

	if (ImGui::RadioButton(Characters::Name(partner), m_previewPartner))
		m_previewPartner = true;

	if (!m_previewPartner)
	{
		DrawPreview(character, palette);
		return;
	}

	if (!m_thumbnails.DrawSheet(partner, palette.companion.data(), ImGui::GetContentRegionAvail().x))
		ImGui::TextDisabled("%s", "Reading the picture...");
}

void PaletteLibraryWindow::DrawOriginalColours()
{
	const PaletteCatalog::Character* const active = ShownCharacter();
	const uint8_t* const original = active != nullptr ? StockPalettes::GetRow(active->chara, 0, 0) : nullptr;

	if (original == nullptr || !BasePals::Has(active->chara, 0))
	{
		ImGui::TextWrapped("%s", "Pick a palette to see it here.");
		return;
	}

	ImGui::TextDisabled("%s", active->name.c_str());
	ImGui::TextUnformatted("Original colours");
	ImGui::Spacing();

	if (!m_thumbnails.DrawSheet(active->chara, original, ImGui::GetContentRegionAvail().x))
		ImGui::TextDisabled("%s", "Reading the picture...");
}

void PaletteLibraryWindow::DrawDetails()
{
	if (m_selected == nullptr || m_selectedCharacter == nullptr)
	{
		DrawOriginalColours();
		return;
	}

	const PaletteCatalog::Character& character = *m_selectedCharacter;
	const PaletteCatalog::Palette& palette = *m_selected;

	if (m_picks.Count() > 1 && m_picksChara == character.chara)
	{
		DrawPickedDetails(character);
		return;
	}

	ImGui::TextDisabled("%s", character.name.c_str());
	ImGui::TextWrapped("%s", palette.title.c_str());

	if (palette.info.creator[0] != '\0')
		ImGui::TextDisabled("by %s", palette.info.creator);

	if (palette.info.description[0] != '\0')
		ImGui::TextWrapped("%s", palette.info.description);

	ImGui::Spacing();
	DrawPartnerPreview(character, palette);
	ImGui::Spacing();
	DrawWearButtons(character, palette);
	ImGui::Spacing();

	const int main = Characters::MainOf(character.chara);

	if (main >= 0)
	{
		ImGui::TextDisabled("To publish it, pick it in a %s palette.", Characters::Name(main));
		return;
	}

	m_online.DrawPublishButton(character.chara,
		{ { palette.file, palette.title, palette.info.creator, palette.companionTitle } });
}

void PaletteLibraryWindow::DrawWearButtons(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette)
{
	bool any = false;

	for (int seat = 0; seat < kSeats; ++seat)
	{
		if (m_wornChara[seat] != character.chara)
			continue;

		any = true;

		ImGui::PushID(seat);
		ImGui::BeginDisabled(!PaletteControl::CanEdit(seat));

		char label[48] = {};
		SeatLabel("Wear", seat, label, sizeof(label));

		if (ImGui::Button(label))
			PaletteChoice::Wear(seat, palette.file.c_str());

		ImGui::SameLine();
		SeatLabel("Edit", seat, label, sizeof(label));

		if (ImGui::Button(label) && PaletteChoice::Wear(seat, palette.file.c_str()))
			OpenPaletteEditor();

		ImGui::EndDisabled();
		ImGui::PopID();
	}

	if (!any)
		ImGui::TextDisabled("%s", "This character is not in the match.");
}
