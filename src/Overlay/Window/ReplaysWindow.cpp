#include "Overlay/Window/ReplaysWindow.h"

#include "Overlay/ComboNav.h"
#include "Overlay/Hud/Toast.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/BoldText.h"
#include "Overlay/Widgets/ModStyle.h"
#include "Palette/CharacterFaces.h"
#include "Palette/Characters.h"
#include "Replay/ReplayFiles.h"
#include "Replay/ReplayFilter.h"
#include "Replay/ReplayLauncher.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cfloat>

namespace {

constexpr float kScreenShare = 0.85f;
constexpr float kWidest = 1440.0f;
constexpr float kTallest = 880.0f;
constexpr float kFaceWidth = 52.0f;
constexpr float kFaceHeight = 38.0f;
constexpr float kRowPadding = 6.0f;
constexpr float kRounding = 3.0f;
constexpr float kFilterTextWidth = 155.0f;
constexpr float kFilterCharaWidth = 150.0f;
constexpr float kShortestTable = 200.0f;
constexpr size_t kHeadersPerFrame = 24;
constexpr size_t kBytesPerKb = 1024;

constexpr ImU32 kWinFill = IM_COL32(0x10, 0x6b, 0x4b, 210);
constexpr ImU32 kWinEdge = IM_COL32(0x34, 0xd3, 0x99, 220);
constexpr ImU32 kWinText = IM_COL32(0xa7, 0xf3, 0xd0, 255);

const char* CharacterName(int chara)
{
	return chara == ReplayFile::kNobody ? "-" : Characters::Name(chara);
}

void OpenFolder()
{
	const std::string folder = ReplayFiles::Folder();
	CreateDirectoryA(folder.c_str(), nullptr);
	ShellExecuteA(nullptr, "open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void DrawWinBadge(const ImVec2& at)
{
	constexpr const char* kLabel = "WIN";
	ImDrawList* const draw = ImGui::GetWindowDrawList();
	const ImVec2 text = ImGui::CalcTextSize(kLabel);
	const ImVec2 padding = Ui::Scaled(5.0f, 1.0f);
	const ImVec2 corner(at.x + text.x + padding.x * 2.0f, at.y + text.y + padding.y * 2.0f);

	draw->AddRectFilled(at, corner, kWinFill, Ui::Scaled(kRounding));
	draw->AddRect(at, corner, kWinEdge, Ui::Scaled(kRounding));
	draw->AddText(ImVec2(at.x + padding.x, at.y + padding.y), kWinText, kLabel);
}

}

ReplaysWindow::ReplaysWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void ReplaysWindow::BeforeDraw()
{
	const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
	const ImVec2 size((std::min)(screen.x * kScreenShare, Ui::Scaled(kWidest)),
		(std::min)(screen.y * kScreenShare, Ui::Scaled(kTallest)));

	ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(Ui::Scaled(760.0f, 480.0f), ImVec2(FLT_MAX, FLT_MAX));
}

void ReplaysWindow::OnClosed()
{
	m_faces.Release();
}

void ReplaysWindow::SyncFiles()
{
	if (m_revision == ReplayFiles::Revision())
		return;

	const std::vector<std::string>& files = ReplayFiles::List();
	m_revision = ReplayFiles::Revision();
	m_entries.clear();
	m_entries.reserve(files.size());
	m_read = 0;
	m_filterChanged = true;

	for (const std::string& file : files)
	{
		Entry entry;
		entry.file = file;
		entry.parts = ReplayFileNames::Parse(file);
		m_entries.push_back(std::move(entry));
	}
}

void ReplaysWindow::ReadHeader(Entry& entry)
{
	if (!ReplayFiles::ReadInfo(entry.file, entry.info))
		return;

	entry.parts.time = entry.info.time;
	entry.parts.hasTime = true;

	for (int side = 0; side < ReplayFile::kPlayers; ++side)
	{
		const std::string name = ReplayFiles::PlayerName(entry.info, side);
		entry.parts.charas[side] = entry.info.players[side].chara;

		if (!name.empty())
			entry.parts.players[side] = name;
	}
}

void ReplaysWindow::ReadPendingHeaders()
{
	if (m_read >= m_entries.size())
		return;

	const size_t stop = (std::min)(m_entries.size(), m_read + kHeadersPerFrame);

	for (; m_read < stop; ++m_read)
		ReadHeader(m_entries[m_read]);

	m_filterChanged = true;
}

void ReplaysWindow::RebuildVisible()
{
	if (!m_filterChanged)
		return;

	m_filterChanged = false;
	m_visible.clear();

	const ReplayFilter::Wanted player = { m_player.text, m_player.chara };
	const ReplayFilter::Wanted opponent = { m_opponent.text, m_opponent.chara };

	for (int i = 0; i < static_cast<int>(m_entries.size()); ++i)
	{
		const ReplayFileNames::Parts& parts = m_entries[i].parts;
		const ReplayFilter::Side sides[ReplayFile::kPlayers] = {
			{ parts.players[0], CharacterName(parts.charas[0]), parts.charas[0] },
			{ parts.players[1], CharacterName(parts.charas[1]), parts.charas[1] },
		};

		if (ReplayFilter::Matches(sides, player, opponent))
			m_visible.push_back(i);
	}
}

bool ReplaysWindow::IsFiltering() const
{
	return m_player.text[0] != '\0' || m_opponent.text[0] != '\0' || m_player.chara != ReplayFile::kNobody ||
		m_opponent.chara != ReplayFile::kNobody;
}

void ReplaysWindow::Draw()
{
	m_faces.BeginFrame();
	SyncFiles();
	ReadPendingHeaders();
	RebuildVisible();

	DrawToolbar();
	ImGui::Separator();
	DrawFilterBar();
	ImGui::Spacing();

	const float footer = ImGui::GetTextLineHeightWithSpacing() * (ReplayFiles::StatusText().empty() ? 1.5f : 2.5f);
	DrawTable((std::max)(Ui::Scaled(kShortestTable), ImGui::GetContentRegionAvail().y - footer));

	ImGui::Spacing();
	DrawFooter();
}

void ReplaysWindow::DrawToolbar()
{
	bool savesEach = ReplayFiles::SavesEach();

	if (ImGui::Checkbox("Save each new replay to a file", &savesEach))
		ReplayFiles::SetSavesEach(savesEach);

	ImGui::SameLine();
	UiText::Help("Every match the game can save is saved without asking, and a copy goes to MBTL-IM\\Replays as a "
		"separate file. The game keeps only 400 replays and deletes the oldest ones. This folder has no limit. "
		"Files are named after the two players, or P1 and P2 when Steam cannot find a name.");

	ImGui::SameLine();
	ImGui::BeginDisabled(!ReplayFiles::HasGameFolder());

	if (ImGui::Button("Export all"))
		ReplayFiles::ExportAll();

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Copies every replay in the game's list. Anything already in the folder is left alone.");

	ImGui::SameLine();

	if (ImGui::Button("Open folder"))
		OpenFolder();

	ImGui::SameLine();

	if (ImGui::Button("Refresh"))
		ReplayFiles::Refresh();
}

void ReplaysWindow::DrawSideFilter(const char* hint, SideFilter& side)
{
	constexpr const char* kAny = "Any character";
	ImGui::PushID(hint);
	ImGui::SetNextItemWidth(Ui::Scaled(kFilterTextWidth));

	if (ImGui::InputTextWithHint("##name", hint, side.text, sizeof(side.text)))
		m_filterChanged = true;

	const int before = side.chara;
	ImGui::SameLine();
	ImGui::SetNextItemWidth(Ui::Scaled(kFilterCharaWidth));

	if (ImGui::BeginCombo("##character", side.chara == ReplayFile::kNobody ? kAny : CharacterName(side.chara)))
	{
		for (int chara = ReplayFile::kNobody; chara < Characters::kCount; ++chara)
		{
			const bool selected = side.chara == chara;

			if (ImGui::Selectable(chara == ReplayFile::kNobody ? kAny : CharacterName(chara), selected))
				side.chara = chara;

			ComboNav::KeepSelectedInView(selected);
		}

		ImGui::EndCombo();
	}

	side.chara = (std::clamp)(side.chara + ComboNav::WheelSteps(), ReplayFile::kNobody, Characters::kCount - 1);
	m_filterChanged |= side.chara != before;
	ImGui::PopID();
}

void ReplaysWindow::DrawCount()
{
	const int total = static_cast<int>(m_entries.size());
	const int shown = static_cast<int>(m_visible.size());

	if (shown == total)
		UiText::Muted("%d replays", total);
	else
		UiText::Muted("%d of %d replays", shown, total);

	if (m_read >= m_entries.size())
		return;

	ImGui::SameLine();
	UiText::Muted("(%zu/%zu)", m_read, m_entries.size());
}

void ReplaysWindow::DrawFilterBar()
{
	DrawSideFilter("Player", m_player);
	ImGui::SameLine();
	UiText::Muted("vs");
	ImGui::SameLine();
	DrawSideFilter("Opponent", m_opponent);

	if (IsFiltering())
	{
		ImGui::SameLine();

		if (ImGui::SmallButton("Clear"))
		{
			m_player = SideFilter();
			m_opponent = SideFilter();
			m_filterChanged = true;
		}
	}

	ImGui::SameLine();
	DrawCount();
}

void ReplaysWindow::DrawDate(const Entry& entry)
{
	if (!entry.parts.hasTime)
	{
		UiText::Muted("-");
		return;
	}

	const SYSTEMTIME& time = entry.parts.time;
	ImGui::Text("%02u/%02u/%04u", time.wDay, time.wMonth, time.wYear);
	UiText::Muted("%02u:%02u:%02u", time.wHour, time.wMinute, time.wSecond);
}

void ReplaysWindow::DrawPlayer(const Entry& entry, int side)
{
	const int chara = entry.parts.charas[side];
	const char* const name = entry.parts.players[side].empty() ? "-" : entry.parts.players[side].c_str();

	m_faces.DrawFile(CharacterFaces::PathOf(chara), CharacterName(chara), Ui::Scaled(kFaceWidth, kFaceHeight));
	ImGui::SameLine(0.0f, Ui::Scaled(8.0f));
	ImGui::BeginGroup();

	const ImVec2 at = ImGui::GetCursorScreenPos();
	const ImVec2 size = BoldText::Size(name);
	BoldText::Draw(ImGui::GetWindowDrawList(), at, ImGui::GetColorU32(ModStyle::kText), name);
	ImGui::Dummy(size);

	if (entry.info.winner == side)
		DrawWinBadge(ImVec2(at.x + size.x + Ui::Scaled(6.0f), at.y - Ui::Scaled(1.0f)));

	UiText::Muted("%s", CharacterName(chara));
	ImGui::EndGroup();
}

void ReplaysWindow::DrawInfo(const Entry& entry)
{
	if (entry.parts.number > 0)
		ImGui::Text("#%03d", entry.parts.number);
	else
		UiText::Muted("-");

	if (entry.info.fileBytes == 0)
		return;

	const unsigned kb = static_cast<unsigned>((entry.info.fileBytes + kBytesPerKb - 1) / kBytesPerKb);

	if (entry.info.isProtected)
		UiText::Good("%u KB, protected", kb);
	else
		UiText::Muted("%u KB", kb);
}

void ReplaysWindow::DrawActions(const Entry& entry, const char* refusal)
{
	ImGui::BeginDisabled(refusal != nullptr);

	if (ImGui::Button("Watch"))
		Watch(entry.file);

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
	{
		ImGui::SetTooltip("%s", refusal != nullptr ? refusal
			: "Plays this file through the game's Replay list. It does not need to be in the list.");
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(!ReplayFiles::HasGameFolder());

	if (ImGui::SmallButton("Load"))
		AddToGameList(entry.file);

	ImGui::EndDisabled();

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Copies it to the game's own replay list. It shows up in the Replay screen under its date.");
}

void ReplaysWindow::DrawRow(const Entry& entry, const char* refusal)
{
	ImGui::PushID(entry.file.c_str());
	ImGui::TableNextRow(ImGuiTableRowFlags_None, Ui::Scaled(kFaceHeight + kRowPadding * 2.0f));

	ImGui::TableNextColumn();
	DrawDate(entry);
	ImGui::TableNextColumn();
	DrawPlayer(entry, 0);
	ImGui::TableNextColumn();
	UiText::Muted("vs");
	ImGui::TableNextColumn();
	DrawPlayer(entry, 1);
	ImGui::TableNextColumn();
	DrawInfo(entry);
	ImGui::TableNextColumn();
	DrawActions(entry, refusal);

	ImGui::PopID();
}

void ReplaysWindow::DrawTable(float height)
{
	if (m_visible.empty())
	{
		if (ImGui::BeginChild("##noreplays", ImVec2(0.0f, height), ImGuiChildFlags_Borders))
			UiText::Muted(m_entries.empty() ? "No replay files yet." : "No replays match the current filters.");

		ImGui::EndChild();
		return;
	}

	constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
		ImGuiTableFlags_SizingStretchProp;

	if (!ImGui::BeginTable("##replays", 6, kFlags, ImVec2(0.0f, height)))
		return;

	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableSetupColumn("Date", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(112.0f));
	ImGui::TableSetupColumn("Player 1", ImGuiTableColumnFlags_WidthStretch, 1.0f);
	ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(26.0f));
	ImGui::TableSetupColumn("Player 2", ImGuiTableColumnFlags_WidthStretch, 1.0f);
	ImGui::TableSetupColumn("Info", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(120.0f));
	ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(140.0f));
	ImGui::TableHeadersRow();

	const char* const refusal = ReplayLauncher::RefusalReason();
	ImGuiListClipper clipper;
	clipper.Begin(static_cast<int>(m_visible.size()));

	while (clipper.Step())
	{
		for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
			DrawRow(m_entries[m_visible[row]], refusal);
	}

	ImGui::EndTable();
}

void ReplaysWindow::DrawFooter()
{
	UiText::Muted("%s", ReplayFiles::GameListText().c_str());

	if (!ReplayFiles::StatusText().empty())
		UiText::Muted("%s", ReplayFiles::StatusText().c_str());
}

void ReplaysWindow::Watch(const std::string& file)
{
	std::string error;

	if (!ReplayFiles::Watch(file, error))
		Toast::Show(ToastKind::Warning, "Replay not started", "%s", error.c_str());
}

void ReplaysWindow::AddToGameList(const std::string& file)
{
	std::string error;

	if (ReplayFiles::AddToGameList(file, error))
		Toast::Show(ToastKind::Success, "Replay added", "%s", "Open the Replay screen again to see it.");
	else
		Toast::Show(ToastKind::Warning, "Replay not added", "%s", error.c_str());
}
