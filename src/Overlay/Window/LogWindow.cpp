#include "Overlay/Window/LogWindow.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"

#include <windows.h>
#include <shellapi.h>

#include <cfloat>
#include <cstdio>
#include <iterator>

namespace {

constexpr DWORD kPullEveryMs = 250;
constexpr size_t kKeptEntries = 2000;
constexpr float kSearchWidth = 220.0f;
constexpr float kTimeColumn = 90.0f;
constexpr float kLevelColumn = 68.0f;

const ImVec4 kWarnColour(0.95f, 0.80f, 0.35f, 1.0f);
const ImVec4 kErrorColour(0.95f, 0.45f, 0.40f, 1.0f);

uint32_t TotalCount(const LogRing& ring)
{
	uint32_t total = 0;

	for (int level = 0; level < static_cast<int>(LogLevel::Count); ++level)
		total += ring.Count(static_cast<LogLevel>(level));

	return total;
}

const char* LevelName(LogLevel level)
{
	switch (level)
	{
	case LogLevel::Warn:
		return "Warn";
	case LogLevel::Error:
		return "Error";
	default:
		return "Info";
	}
}

ImVec4 ColourOf(LogLevel level)
{
	switch (level)
	{
	case LogLevel::Warn:
		return kWarnColour;
	case LogLevel::Error:
		return kErrorColour;
	default:
		return ImGui::GetStyle().Colors[ImGuiCol_Text];
	}
}

std::string FormatTime(uint32_t msOfDay)
{
	const unsigned ms = msOfDay % 1000u;
	const unsigned totalSec = msOfDay / 1000u;
	const unsigned sec = totalSec % 60u;
	const unsigned min = (totalSec / 60u) % 60u;
	const unsigned hour = (totalSec / 3600u) % 24u;

	char buf[24] = {};
	sprintf_s(buf, "%02u:%02u:%02u.%03u", hour, min, sec, ms);
	return buf;
}

std::string FormatLine(const LogEntry& entry)
{
	std::string out = "[" + FormatTime(entry.msOfDay) + "] [" + LevelName(entry.level) + "] " + entry.text;

	if (entry.repeats > 0)
		out += " (x" + std::to_string(entry.repeats + 1) + ")";

	return out;
}

void OpenShellTarget(const std::string& path)
{
	if (path.empty())
		return;

	ShellExecuteA(nullptr, "open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

}

LogWindow::LogWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void LogWindow::BeforeDraw()
{
	ImGui::SetNextWindowSize(ImVec2(Ui::Scaled(820.0f), Ui::Scaled(460.0f)), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(ImVec2(Ui::Scaled(500.0f), Ui::Scaled(260.0f)), ImVec2(FLT_MAX, FLT_MAX));
}

void LogWindow::Draw()
{
	Pull();

	if (m_dirty)
		Filter();

	DrawLoggingState();
	DrawLevels();
	ImGui::SameLine();
	DrawSearch();
	DrawActions();
	DrawLines();
}

void LogWindow::OnClosed()
{
	std::vector<LogEntry>().swap(m_entries);
	std::vector<int>().swap(m_shown);

	m_newest = 0;
	m_total = 0;
	m_pulledAt = 0;
	m_dirty = true;
}

void LogWindow::Pull()
{
	const DWORD now = GetTickCount();

	if (m_pulledAt != 0 && now - m_pulledAt < kPullEveryMs)
		return;

	m_pulledAt = now;

	const LogRing& ring = GetLogHistory();
	const uint32_t newest = ring.Newest();
	const uint32_t total = TotalCount(ring);

	if (newest == m_newest && total == m_total)
		return;

	std::vector<LogEntry> fresh;
	ring.CopySince(m_newest > 0 ? m_newest - 1 : 0, fresh);

	m_newest = newest;
	m_total = total;
	Merge(fresh);

	m_dirty = true;
	m_toBottom = m_follow;
}

void LogWindow::Merge(std::vector<LogEntry>& fresh)
{
	auto first = fresh.begin();

	if (first != fresh.end() && !m_entries.empty() && first->sequence == m_entries.back().sequence)
	{
		m_entries.back() = std::move(*first);
		++first;
	}

	m_entries.insert(m_entries.end(), std::make_move_iterator(first), std::make_move_iterator(fresh.end()));

	if (m_entries.size() > kKeptEntries)
		m_entries.erase(m_entries.begin(), m_entries.begin() + (m_entries.size() - kKeptEntries));
}

void LogWindow::Filter()
{
	m_shown.clear();

	for (int i = 0; i < static_cast<int>(m_entries.size()); ++i)
	{
		if (m_entries[i].sequence > m_clearedAt && Passes(m_entries[i]))
			m_shown.push_back(i);
	}

	m_dirty = false;
}

bool LogWindow::Passes(const LogEntry& entry) const
{
	if (!m_levels[static_cast<int>(entry.level)])
		return false;

	return m_search.PassFilter(entry.text.c_str());
}

void LogWindow::DrawLoggingState()
{
	if (LoggerEnabled())
	{
		UiText::Muted("Also written to %s", GetLogFilePath().c_str());
		return;
	}

	UiText::Warn("The log file is off. Session messages are still kept in memory here.");

	if (ImGui::SmallButton("Turn log file on"))
		SetLogging(true);
}

void LogWindow::DrawLevels()
{
	DrawLevel(LogLevel::Info, "Info");
	ImGui::SameLine();
	DrawLevel(LogLevel::Warn, "Warning");
	ImGui::SameLine();
	DrawLevel(LogLevel::Error, "Error");
}

void LogWindow::DrawLevel(LogLevel level, const char* name)
{
	const int index = static_cast<int>(level);
	const std::string label = std::string(name) + " (" + std::to_string(GetLogHistory().Count(level)) +
		")###level" + std::to_string(index);

	ImGui::PushStyleColor(ImGuiCol_Text, ColourOf(level));

	if (ImGui::Checkbox(label.c_str(), &m_levels[index]))
		m_dirty = true;

	ImGui::PopStyleColor();
}

void LogWindow::DrawSearch()
{
	Ui::SetItemWidth(kSearchWidth);

	if (ImGui::InputTextWithHint("##logsearch", "Search the log", m_search.InputBuf, IM_ARRAYSIZE(m_search.InputBuf)))
	{
		m_search.Build();
		m_dirty = true;
	}
}

void LogWindow::DrawActions()
{
	ImGui::Checkbox("Follow new lines", &m_follow);
	ImGui::SameLine();

	if (ImGui::Button("Copy"))
		CopyShown();

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Copies the lines shown, to paste in a bug report.");

	ImGui::SameLine();

	if (ImGui::Button("Clear"))
	{
		m_clearedAt = m_newest;
		m_dirty = true;
	}

	ImGui::SameLine();

	const std::string file = GetLogFilePath();
	ImGui::BeginDisabled(file.empty());

	if (ImGui::Button("Open log file"))
		OpenShellTarget(file);

	ImGui::EndDisabled();
	ImGui::SameLine();

	if (ImGui::Button("Open folder"))
		OpenShellTarget(GetModRootPath("Logs"));

	UiText::Muted("%d of %d line(s)", static_cast<int>(m_shown.size()), static_cast<int>(m_entries.size()));
}

void LogWindow::DrawLines()
{
	const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter |
		ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;

	if (!ImGui::BeginTable("##loglines", 3, flags, ImGui::GetContentRegionAvail()))
		return;

	ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(kTimeColumn));
	ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthFixed, Ui::Scaled(kLevelColumn));
	ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_WidthStretch);
	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableHeadersRow();

	ImGuiListClipper clipper;
	clipper.Begin(static_cast<int>(m_shown.size()));

	while (clipper.Step())
	{
		for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
			DrawLine(m_entries[m_shown[row]]);
	}

	if (m_toBottom)
	{
		ImGui::SetScrollHereY(1.0f);
		m_toBottom = false;
	}

	ImGui::EndTable();
}

void LogWindow::DrawLine(const LogEntry& entry)
{
	ImGui::PushID(static_cast<int>(entry.sequence));
	ImGui::TableNextRow();

	ImGui::TableNextColumn();
	ImGui::TextDisabled("%s", FormatTime(entry.msOfDay).c_str());

	ImGui::TableNextColumn();
	ImGui::TextColored(ColourOf(entry.level), "%s", LevelName(entry.level));

	ImGui::TableNextColumn();
	ImGui::PushStyleColor(ImGuiCol_Text, ColourOf(entry.level));
	ImGui::Selectable(entry.text.c_str(), false, ImGuiSelectableFlags_SpanAllColumns);
	ImGui::PopStyleColor();

	if (ImGui::BeginPopupContextItem("##logline"))
	{
		if (ImGui::MenuItem("Copy this line"))
			ImGui::SetClipboardText(FormatLine(entry).c_str());

		ImGui::EndPopup();
	}

	if (entry.repeats > 0)
	{
		ImGui::SameLine();
		ImGui::TextDisabled("x%u", entry.repeats + 1);
	}

	ImGui::PopID();
}

void LogWindow::CopyShown() const
{
	std::string text;

	for (const int index : m_shown)
	{
		text += FormatLine(m_entries[index]);
		text += "\n";
	}

	ImGui::SetClipboardText(text.c_str());
}
