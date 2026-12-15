#pragma once

#include "Core/AsyncFileDialog.h"
#include "Overlay/Widgets/CoverArt.h"
#include "Stages/GameStages.h"
#include "Stages/StageLibrary.h"
#include "Stages/StageReplacements.h"
#include "Stages/StageThumbs.h"

#include <cstdint>
#include <string>
#include <vector>

class StagesPanel
{
public:
	void Draw();
	void OnClosed();

private:
	enum class FilterMode
	{
		All,
		Game,
		Added,
	};

	struct Row
	{
		char name[96];
	};

	struct Listed
	{
		int number;
		bool yours;
		bool shown;
		bool replaced;
		bool remodelled;
		std::string name;
		std::string from;
		std::string picture;
	};

	void Refresh();
	void TakeDialogs();
	void BuildRows();
	void PumpQueue();
	void Queue(int index);
	bool Queued(int index) const;
	bool Unlocked(int number) const;

	void Gather();
	void DrawInstalled();
	void DrawListHeader(int gameCount, int addedCount);
	void Filter(std::vector<const Listed*>& out) const;
	void DrawList(const std::vector<const Listed*>& rows, float height);
	void DrawListRow(const Listed& row);
	void DrawRowMenu(const Listed& row);
	void DrawThumb(const Listed& row, const ImVec2& box);
	void DrawDetail(const Listed* row, float height);
	void DrawActions(const Listed& row);
	void DrawMenuBackground(const Listed& row);
	void DrawTuning(const Listed& row);
	void DrawRename(const Listed& row);
	std::string PictureOf(int number, int card) const;
	void DrawLighting();
	void DrawHidden();
	void DrawCard(const StageLibrary::Entry& entry);
	void DrawMusic(const StageLibrary::Entry& entry);

	void DrawAdd();
	void DrawSource();
	void DrawOffers();
	void DrawOfferRow(int index);
	void DrawCustom();
	void DrawReplace();

	void DrawHelp();
	void DrawRestart();

	AsyncFileDialog m_sourceDialog;
	AsyncFileDialog m_folderDialog;
	AsyncFileDialog m_replaceDialog;
	std::vector<Row> m_rows;
	std::vector<int> m_queue;
	std::vector<StageLibrary::Entry> m_entries;
	std::vector<GameStages::Own> m_own;
	std::vector<GameStages::Own> m_hidden;
	std::vector<GameStages::Track> m_tracks;
	std::vector<StageReplacements::Replacement> m_replaced;
	std::vector<Listed> m_listed;
	CoverArt m_art;
	FilterMode m_filterMode = FilterMode::All;
	char m_search[64] = {};
	int m_selected = -1;
	int m_renaming = -1;
	int m_live = -1;
	bool m_focusRename = false;
	char m_rename[96] = {};
	std::vector<StageThumbs::Card> m_thumbs;
	std::vector<int> m_unlocked;
	uint32_t m_revision = 0;
	bool m_learned = false;
	int m_freeNumbers = 0;
	int m_pickerUsed = 0;
	int m_pickerCapacity = 0;
	int m_templateCard = 0;
	int m_lastCard = 0;
	int m_replaceNumber = 0;
};
