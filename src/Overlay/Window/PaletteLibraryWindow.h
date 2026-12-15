#pragma once

#include "Core/BackgroundJob.h"
#include "Overlay/Widgets/CoverArt.h"
#include "Overlay/Widgets/PalettePicks.h"
#include "Overlay/Widgets/PaletteThumbnails.h"
#include "Overlay/Window/IWindow.h"
#include "Overlay/Window/OnlinePalettesView.h"
#include "Overlay/Window/PalettePackPublisher.h"
#include "Palette/PaletteCatalog.h"
#include "Palette/PaletteLocalPacks.h"
#include "Palette/PaletteOwner.h"

#include <atomic>
#include <string>
#include <vector>

class PaletteLibraryWindow : public IWindow
{
public:
	PaletteLibraryWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags = 0);

protected:
	void BeforeDraw() override;
	void Draw() override;
	void OnClosed() override;

private:
	enum class Order
	{
		OldestFirst,
		NewestFirst,
		ByName,
	};

	static constexpr int kSeats = PaletteOwner::kSeats;

	void StartScan();
	void TakeScan();
	void SortCharacter(PaletteCatalog::Character& character) const;
	void SortAllCharacters();
	void EnsureActiveCharacter();
	void FindSelected();
	void ClearSelection();
	void ReadWorn();

	void DrawLocalTab();
	void DrawHelpPopup();
	void DrawDeleteConfirm();
	void ConfirmDelete();
	void DrawToolbar();
	void DrawPackControls();
	void DrawAddToPackPopup();
	void DrawNewPackPopup();
	void DrawCharacterList(float width, float height);
	void DrawCharacterRow(const PaletteCatalog::Character& character, int matchingCount, float textWidth);
	void DrawRightPane(float height);
	void DrawCards(const PaletteCatalog::Character& character);
	void DrawRow(const PaletteCatalog::Character& character, int first, int end, const ImVec2& cell);
	void DrawCard(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette, const ImVec2& cell,
		int index);
	void PickCard(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette, int index,
		bool shift, bool ctrl);
	bool IsPicked(int chara, const std::string& file) const;
	void DrawPickedDetails(const PaletteCatalog::Character& character);
	void DrawCardMenu(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette);

	void DrawDetails();
	void DrawOriginalColours();
	void DrawMemberPicker();
	void DrawPartnerPreview(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette);
	void DrawPreview(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette);
	void DrawOrderPicker();
	void DrawWearButtons(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette);

	const PaletteCatalog::Character* ActiveCharacter() const;
	const PaletteCatalog::Character* ShownCharacter() const;
	const PaletteCatalog::Character* Find(int chara) const;
	bool MatchesFilters(const PaletteCatalog::Character& character, const PaletteCatalog::Palette& palette) const;
	void CollectMatches(const PaletteCatalog::Character& character);
	int CountMatches(const PaletteCatalog::Character& character) const;
	bool IsListed(const PaletteCatalog::Character& character) const;
	std::vector<PaletteLocalPacks::Item> CurrentPackTargets() const;
	std::string SidesOf(int chara) const;
	bool IsWorn(int chara, const char* file) const;

	std::vector<PaletteCatalog::Character> m_characters;
	std::vector<PaletteCatalog::Character> m_scanned;
	std::vector<const PaletteCatalog::Palette*> m_matches;

	BackgroundJob m_scanJob;
	std::atomic<bool> m_wantsScan = false;
	bool m_scanStarted = false;

	PaletteThumbnails m_thumbnails;
	OnlinePalettesView m_online;
	PalettePackPublisher m_packPublisher;
	CoverArt m_charaArt;
	int m_previewSub = 0;
	bool m_previewPartner = false;
	bool m_showPartner = false;
	Order m_order = Order::OldestFirst;

	int m_activeChara = -1;
	const PaletteCatalog::Character* m_selectedCharacter = nullptr;
	const PaletteCatalog::Palette* m_selected = nullptr;
	int m_selectedChara = -1;
	std::string m_selectedFile;

	PalettePicks m_picks;
	int m_picksChara = -1;

	int m_deleteChara = -1;
	std::string m_deleteFile;
	std::string m_deleteTitle;
	bool m_deleteRequested = false;
	bool m_deleteFailed = false;

	int m_wornChara[kSeats] = { -1, -1, -1, -1 };
	const char* m_wornFile[kSeats] = {};

	int m_activePack = -1;
	bool m_openAddToPack = false;
	bool m_openNewPack = false;
	bool m_openHelp = false;
	char m_newPackName[32] = {};
	char m_filter[64] = {};
};
