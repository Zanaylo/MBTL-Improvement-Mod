#pragma once

#include "Overlay/Widgets/CoverArt.h"
#include "Overlay/Window/IWindow.h"
#include "Replay/ReplayFileNames.h"

#include <string>
#include <vector>

class ReplaysWindow : public IWindow
{
public:
	ReplaysWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags = 0);

protected:
	void BeforeDraw() override;
	void Draw() override;
	void OnClosed() override;

private:
	struct Entry
	{
		std::string file;
		ReplayFileNames::Parts parts;
		ReplayFile::Info info;
	};

	struct SideFilter
	{
		char text[64] = {};
		int chara = ReplayFile::kNobody;
	};

	void SyncFiles();
	void ReadPendingHeaders();
	void ReadHeader(Entry& entry);
	void RebuildVisible();
	bool IsFiltering() const;

	void DrawToolbar();
	void DrawFilterBar();
	void DrawSideFilter(const char* hint, SideFilter& side);
	void DrawCount();
	void DrawTable(float height);
	void DrawRow(const Entry& entry, const char* refusal);
	void DrawDate(const Entry& entry);
	void DrawPlayer(const Entry& entry, int side);
	void DrawInfo(const Entry& entry);
	void DrawActions(const Entry& entry, const char* refusal);
	void DrawFooter();

	void Watch(const std::string& file);
	void AddToGameList(const std::string& file);

	CoverArt m_faces;
	std::vector<Entry> m_entries;
	std::vector<int> m_visible;
	SideFilter m_player;
	SideFilter m_opponent;
	size_t m_read = 0;
	int m_revision = -1;
	bool m_filterChanged = true;
};
