#include "Overlay/Window/MainWindow.h"

#include "Addons/AddonHostTable.h"
#include "Addons/AddonManager.h"
#include "Core/Hotkeys.h"
#include "Core/PngImage.h"
#include "Core/Settings.h"
#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/TextureGraveyard.h"
#include "Game/ModFiles.h"
#include "Game/ModPacks.h"
#include "Music/BgmControl.h"
#include "Network/ModHandshake.h"
#include "Network/NetLink.h"
#include "Network/PaletteShare.h"
#include "Overlay/ComboNav.h"
#include "Overlay/UiScale.h"
#include "Overlay/UiText.h"
#include "Overlay/Widgets/BoldText.h"
#include "Overlay/Widgets/Cards.h"
#include "Overlay/Widgets/ModStyle.h"
#include "Overlay/Widgets/WornPaletteLabel.h"
#include "Overlay/Window/MainTabs.h"
#include "Overlay/WindowContainer/WindowContainer.h"
#include "Palette/Characters.h"
#include "Palette/PaletteChoice.h"
#include "Palette/PaletteControl.h"
#include "Palette/PaletteLibrary.h"
#include "Palette/PaletteOwner.h"
#include "Replay/ReplayFiles.h"
#include "Stages/StageImport.h"
#include "Stages/StageLibrary.h"
#include "Stages/StageOnline.h"

#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr float kBaseWidthInFonts = 34.0f;
constexpr float kHeightShare = 0.88f;
constexpr float kOptionWidth = 160.0f;
constexpr const char* kPalette = "Palette";

void Description(const char* text)
{
	UiText::Muted("%s", text);
}

void DrawLogCounts()
{
	const LogRing& history = GetLogHistory();
	const uint32_t errors = history.Count(LogLevel::Error);
	const uint32_t warnings = history.Count(LogLevel::Warn);

	if (errors == 0 && warnings == 0)
	{
		Description("Every message of this session, with filters. Nothing went wrong so far.");
		return;
	}

	UiText::Warn("%u error(s) and %u warning(s) this session. Open the log to see them.", errors, warnings);
}

}

MainWindow::MainWindow(const std::string& title, bool closable, const WindowContainer& windows)
	: IWindow(title, closable)
	, m_windows(windows)
	, m_training(windows)
{
}

MainWindow::~MainWindow()
{
	ReleaseLogo();
}

void MainWindow::ReleaseLogo()
{
	if (m_logo != nullptr)
	{
		TextureGraveyard::Bury(m_logo);
		m_logo = nullptr;
	}

	m_logoTried = false;
}

void MainWindow::EnsureLogo()
{
	if (m_logoTried)
		return;

	IDirect3DDevice9* const device = DeviceHooks::Device();

	if (device == nullptr)
		return;

	m_logoTried = true;

	const HMODULE module = GetModModuleHandle();
	if (module == nullptr)
		return;

	const HRSRC found = FindResourceA(module, "MBTL_ICON_PNG", reinterpret_cast<LPCSTR>(RT_RCDATA));
	if (found == nullptr)
		return;

	const DWORD size = SizeofResource(module, found);
	const HGLOBAL loaded = LoadResource(module, found);
	if (size == 0 || loaded == nullptr)
		return;

	const void* const raw = LockResource(loaded);
	if (raw == nullptr)
		return;

	const auto* const bytes = static_cast<const uint8_t*>(raw);
	const std::vector<uint8_t> blob(bytes, bytes + size);

	int width = 0;
	int height = 0;
	std::vector<uint8_t> pixels;

	if (!PngImage::Decode(blob, width, height, pixels) || width <= 0 || height <= 0)
		return;

	IDirect3DTexture9* texture = nullptr;
	if (FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)))
		return;

	D3DLOCKED_RECT locked = {};
	if (FAILED(texture->LockRect(0, &locked, nullptr, 0)))
	{
		texture->Release();
		return;
	}

	const size_t rowBytes = static_cast<size_t>(width) * 4;
	for (int y = 0; y < height; ++y)
	{
		std::memcpy(static_cast<uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch,
			pixels.data() + static_cast<size_t>(y) * rowBytes, rowBytes);
	}

	texture->UnlockRect(0);
	m_logo = texture;
}

void MainWindow::BeforeDraw()
{
	const ImGuiStyle& style = ImGui::GetStyle();
	const float titleWidth = ImGui::CalcTextSize(m_title.c_str()).x;
	const float decorations = ImGui::GetFontSize() * 2.0f + style.FramePadding.x * 4.0f +
		style.ItemInnerSpacing.x * 2.0f;

	const float base = ImGui::GetFontSize() * kBaseWidthInFonts;
	const float ceiling = ImGui::GetIO().DisplaySize.y * kHeightShare;

	ImGui::SetNextWindowSizeConstraints(ImVec2((std::max)(titleWidth + decorations, base), 0.0f),
		ImVec2(FLT_MAX, ceiling > 0.0f ? ceiling : FLT_MAX));
	ImGui::SetNextWindowSize(ImVec2(base, 0.0f), ImGuiCond_FirstUseEver);
}

void MainWindow::Draw()
{
	DrawBanner();
	DrawTabs();
}

void MainWindow::DrawBanner()
{
	EnsureLogo();

	ImDrawList* const draw = ImGui::GetWindowDrawList();
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const float availW = ImGui::GetContentRegionAvail().x;
	const float badgeSide = Ui::Scaled(28.0f);
	const float gap = Ui::Scaled(10.0f);
	const ImVec2 badgeMax(pos.x + badgeSide, pos.y + badgeSide);

	if (m_logo != nullptr)
	{
		draw->AddImageRounded(
			static_cast<ImTextureID>(reinterpret_cast<intptr_t>(m_logo)),
			pos, badgeMax,
			ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
			IM_COL32_WHITE, Ui::Scaled(4.0f));
	}
	else
	{
		draw->AddRectFilled(pos, badgeMax, ImGui::GetColorU32(ModStyle::kAccent), Ui::Scaled(5.0f));

		const ImVec2 markSize = BoldText::Size("MB");
		BoldText::Draw(draw,
			ImVec2(pos.x + (badgeSide - markSize.x) * 0.5f, pos.y + (badgeSide - markSize.y) * 0.5f),
			ImGui::GetColorU32(ModStyle::kAccentText), "MB");
	}

	const char* const title = "MBTL IMPROVEMENT MOD";
	const ImVec2 titlePos(pos.x + badgeSide + gap, pos.y + (badgeSide - ImGui::GetFontSize()) * 0.5f);
	BoldText::Draw(draw, titlePos, ImGui::GetColorU32(ModStyle::kText), title);

	char status[64] = {};
	const bool online = NetLink::InSession();
	sprintf_s(status, online ? "Online  v%s" : "v%s", MBTL_IM_VERSION);

	const ImVec2 statusSize = ImGui::CalcTextSize(status);
	const float padX = Ui::Scaled(9.0f);
	const float padY = Ui::Scaled(3.0f);
	const float dotR = Ui::Scaled(3.5f);
	const float dotGap = dotR * 2.0f + Ui::Scaled(6.0f);
	const float pillW = statusSize.x + dotGap + padX * 2.0f;
	const float pillH = statusSize.y + padY * 2.0f;
	const ImVec2 pillMin(pos.x + availW - pillW, pos.y + (badgeSide - pillH) * 0.5f);
	const ImVec2 pillMax(pillMin.x + pillW, pillMin.y + pillH);

	if (pillMin.x > titlePos.x + BoldText::Size(title).x + Ui::Scaled(12.0f))
	{
		const ImVec4 pillBg = online
			? ImVec4(0.220f, 0.659f, 0.961f, 0.16f)
			: ModStyle::kCard;
		const ImVec4 pillEdge = online
			? ImVec4(0.220f, 0.659f, 0.961f, 0.50f)
			: ModStyle::kCardEdge;

		draw->AddRectFilled(pillMin, pillMax, ImGui::GetColorU32(pillBg), pillH * 0.5f);
		draw->AddRect(pillMin, pillMax, ImGui::GetColorU32(pillEdge), pillH * 0.5f);
		draw->AddCircleFilled(
			ImVec2(pillMin.x + padX + dotR, (pillMin.y + pillMax.y) * 0.5f),
			dotR, ImGui::GetColorU32(online ? ModStyle::kAccentBright : ModStyle::kAccent));
		draw->AddText(
			ImVec2(pillMin.x + padX + dotGap, pillMin.y + padY),
			ImGui::GetColorU32(online ? ModStyle::kAccentBright : ModStyle::kMuted),
			status);
	}

	ImGui::Dummy(ImVec2(availW, badgeSide + Ui::Scaled(4.0f)));
	ImGui::Separator();
	ImGui::Spacing();
}

void MainWindow::DrawTabs()
{
	struct TabEntry
	{
		MainTabs::Tab id;
		void (MainWindow::*draw)();
		void (MainWindow::*hidden)();
	};

	static constexpr TabEntry kTabs[] = {
		{ MainTabs::Tab_Training, &MainWindow::DrawTrainingTab, nullptr },
		{ MainTabs::Tab_Visuals, &MainWindow::DrawVisualsTab, nullptr },
		{ MainTabs::Tab_Audio, &MainWindow::DrawAudioTab, nullptr },
		{ MainTabs::Tab_Online, &MainWindow::DrawOnlineTab, nullptr },
		{ MainTabs::Tab_Mod, &MainWindow::DrawModTab, nullptr },
		{ MainTabs::Tab_Debug, &MainWindow::DrawDebugTab, nullptr },
		{ MainTabs::Tab_Config, &MainWindow::DrawConfigTab, nullptr },
	};

	if (!ImGui::BeginTabBar("##main", ImGuiTabBarFlags_FittingPolicyShrink))
		return;

	bool configOpen = false;

	for (const TabEntry& tab : kTabs)
	{
		if (!ImGui::BeginTabItem(MainTabs::Label(tab.id)))
			continue;

		if (tab.id == MainTabs::Tab_Config)
			configOpen = true;

		ImGui::Spacing();
		(this->*tab.draw)();
		ImGui::EndTabItem();
	}

	if (!configOpen)
		m_config.CancelCapture();

	ImGui::EndTabBar();
}

IWindow* MainWindow::LauncherTitle(const char* title, WindowType type) const
{
	IWindow* const window = m_windows.GetWindow(type);
	if (window == nullptr)
		return nullptr;

	if (Cards::TitleWithToggle(title, window->IsOpen()))
		window->Toggle();

	return window;
}

void MainWindow::DrawTrainingTab()
{
	m_training.Draw();
}

void MainWindow::DrawVisualsTab()
{
	DrawPalettesSection();
	DrawPaletteLibrarySection();
	DrawPerformanceSection();
	DrawStagesSection();
}

void MainWindow::DrawAudioTab()
{
	DrawMusicSection();
}

void MainWindow::DrawOnlineTab()
{
	DrawOnlineSection();
	DrawReplaysSection();
}

void MainWindow::DrawModTab()
{
	DrawAddonButtons();
	DrawModsSection();
}

void MainWindow::DrawDebugTab()
{
	DrawLogSection();
	DrawDebugViewSection();
}

void MainWindow::DrawConfigTab()
{
	m_config.Draw();
}

void MainWindow::DrawPalettesSection()
{
	const Cards::Scope card("##paletteEditor");
	if (!card)
		return;

	LauncherTitle("Palette editor", WindowType_Palette);
	Description("Edit character colours live, import or export PNGs, and wear saved palettes.");

	ImGui::SeparatorText("Character Palette");

	for (int seat = 0; seat < PaletteOwner::kSeats; ++seat)
		DrawPaletteChooser(seat);

	ImGui::TextDisabled("Previous palette %s,", Hotkeys::Describe(Hotkeys::Action_PreviousPalette));
	ImGui::SameLine();
	ImGui::TextDisabled("next palette %s", Hotkeys::Describe(Hotkeys::Action_NextPalette));

	if (ImGui::TreeNode("Palette options"))
	{
		DrawPaletteOptions();
		ImGui::TreePop();
	}
}

void MainWindow::DrawPaletteLibrarySection()
{
	const Cards::Scope card("##paletteLibrary");
	if (!card)
		return;

	LauncherTitle("Palette library", WindowType_PaletteLibrary);
	Description("See every saved palette as a card, and download or publish palettes and packs online.");
}

void MainWindow::DrawPaletteChooser(int player)
{
	const int chara = PaletteOwner::CharaNumber(player);

	if (chara < 0 && PaletteOwner::MemberOf(player) > 0)
		return;

	if (chara < 0)
	{
		ImGui::TextDisabled("P%d: no character yet", PaletteOwner::SideOf(player) + 1);
		return;
	}

	ImGui::PushID(player);

	ImGui::Text("P%d", PaletteOwner::SideOf(player) + 1);
	ImGui::SameLine();
	ImGui::TextDisabled("%s", Characters::Name(chara));

	const char* const worn = PaletteChoice::WornFile(player);
	const bool bare = worn[0] == '\0';

	ImGui::BeginDisabled(!PaletteControl::CanEdit(player));
	Ui::SetItemWidth(kOptionWidth);

	if (ImGui::BeginCombo("##worn", WornPaletteLabel::Of(chara, worn).c_str()))
	{
		if (ImGui::Selectable(WornPaletteLabel::kDefault, bare))
			PaletteChoice::Bare(player);

		ComboNav::KeepSelectedInView(bare);

		for (int i = 0; i < PaletteLibrary::GetCount(chara); ++i)
		{
			const char* const file = PaletteLibrary::GetName(chara, i);
			const bool selected = !bare && std::strcmp(file, worn) == 0;

			ImGui::PushID(i);

			if (ImGui::Selectable(file, selected))
				PaletteChoice::Wear(player, file);

			ComboNav::KeepSelectedInView(selected);
			ImGui::PopID();
		}

		ImGui::EndCombo();
	}

	const int steps = ComboNav::WheelSteps();
	if (steps != 0)
		PaletteChoice::Step(player, steps);

	ImGui::SameLine();

	if (ImGui::Button("Rescan"))
		PaletteLibrary::Rescan(chara);

	ImGui::EndDisabled();
	ImGui::PopID();
}

void MainWindow::DrawPaletteOptions()
{
	if (ImGui::Checkbox("Group by part", &g_settings.paletteGroupByPart))
		Settings::SaveBool(kPalette, "GroupByPart", g_settings.paletteGroupByPart);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Groups the colours by part (hair, skin, shoes) like the game's colour screen, using the "
			"game's own colour table.");

	if (ImGui::Checkbox("Flash the selected colour on the character", &g_settings.paletteFlashEntry))
		Settings::SaveBool(kPalette, "FlashEntry", g_settings.paletteFlashEntry);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("When you pick a colour, everything else goes dark and that colour blinks on the character, "
			"so you can see what it changes.");

	if (ImGui::Checkbox("Filter junk colours", &g_settings.paletteFilterJunk))
		Settings::SaveBool(kPalette, "FilterJunk", g_settings.paletteFilterJunk);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Hides colours this character never uses and the green filler in empty slots. Colours the "
			"game's own colour screen offers always stay.");

	if (ImGui::Checkbox("See the other player's colours", &g_settings.showOnlinePalettes))
		Settings::SaveBool(kPalette, "ShowOnlinePalettes", g_settings.showOnlinePalettes);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("On: you see the palette they picked. Off: their side uses the game's colours. This does not "
			"change whether yours is sent.");

	if (ImGui::Checkbox("Send my palette to the other player", &g_settings.sharePalettes))
		Settings::SaveBool("Netplay", "SharePalettes", g_settings.sharePalettes);

	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Online, sends your palette to your opponent through the mod's Steam channel. They see it if "
			"they also run the mod.");

	if (PaletteControl::IsSpectating())
		ImGui::TextDisabled("spectating: you see each player's own colours");
	else if (PaletteControl::LocalPlayer() >= 0)
		ImGui::TextDisabled(PaletteControl::LocalPlayer() == 0 ? "you are playing P1" : "you are playing P2");
	else
		ImGui::TextDisabled("you can change the colours of both characters");
}

void MainWindow::DrawPerformanceSection()
{
	const Cards::Scope card("##performance");
	if (!card)
		return;

	LauncherTitle("Performance and graphics", WindowType_Performance);
	Description("Resolution, shaders, frame pacing, POTATO MODE and where the time in each frame goes.");
}

void MainWindow::DrawStagesSection()
{
	const Cards::Scope card("##stages");
	if (!card)
		return;

	LauncherTitle("Stages", WindowType_Stages);
	Description("Import stages from other French-Bread games you own, use hidden stages, and manage stage picks.");
	UiText::Good("%d stage(s) installed.", StageLibrary::Count());
	UiText::Muted("%s", StageImport::StatusText());
}

void MainWindow::DrawMusicSection()
{
	const Cards::Scope card("##music");
	if (!card)
		return;

	LauncherTitle("Music", WindowType_Music);
	Description("All tracks, your own music, and the rules for what plays where.");

	if (!BgmControl::IsHooked())
	{
		UiText::Warn("Music control is off: %s", BgmControl::StatusText());
		return;
	}

	UiText::Muted("%s", BgmControl::StatusText());
}

void MainWindow::DrawOnlineSection()
{
	{
		const Cards::Scope card("##netplay");
		if (card)
		{
			LauncherTitle("Netplay and rollback", WindowType_Netplay);
			Description("Rollback metrics, netcode options, connection speed, who in the room has the mod, and your "
				"opponents.");

			if (ImGui::Checkbox("Hold back added stages online", &g_settings.stageHoldBack))
				Settings::SaveBool("Netplay", "HoldBackAddedStages", g_settings.stageHoldBack);

			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Online, stages the game does not ship with are taken out of the picker unless the "
					"other side runs the mod with the same stages.");

			if (StageOnline::AddedCount() > 0)
				UiText::Muted("%s", StageOnline::StatusText());

			if (PaletteControl::IsOnline())
				UiText::Muted("%s", PaletteShare::GetStatusText());

			if (!NetLink::InSession())
			{
				UiText::Muted("Not currently in an online session.");
			}
			else
			{
				UiText::Muted("%s", ModHandshake::StatusText());
				const NetLink::Snapshot& link = NetLink::Current();

				if (link.hasPeer && link.ggpoRead)
				{
					UiText::Good("connection %s%s, ping %d ms, %d kbps, frames behind %d/%d, pending %d",
						NetLink::StateName(link.peer.state), link.synchronizing ? " (synchronizing)" : "",
						link.peer.ping, link.peer.kbps, link.peer.localBehind, link.peer.remoteBehind,
						link.peer.pending);
				}
				else if (link.hasPeer)
				{
					UiText::Muted("connection %s, rollback layout could not be read",
						NetLink::StateName(link.peer.state));
				}
			}
		}
	}
}

void MainWindow::DrawReplaysSection()
{
	const Cards::Scope card("##replays");
	if (!card)
		return;

	LauncherTitle("Replays", WindowType_Replays);
	Description("Browse, search, watch and export saved replay files.");

	const int count = static_cast<int>(ReplayFiles::List().size());

	if (count > 0)
		UiText::Good("%d replay file(s) saved.", count);
	else
		UiText::Muted("No replay files yet.");
}

void MainWindow::DrawModsSection()
{
	const Cards::Scope card("##mods");
	if (!card)
		return;

	LauncherTitle("Mods", WindowType_Mods);
	Description("Folders and zips in MBTL-IM\\Packs and mods, plus add-ons in MBTL-IM\\Addons.");

	if (ModPacks::Count() > 0)
	{
		UiText::Good("%d of %d mod(s) on, %d file(s).", ModPacks::EnabledCount(), ModPacks::Count(),
			ModPacks::FileCount());
	}

	if (AddonManager::Count() > 0)
		UiText::Good("%d of %d add-on(s) loaded.", AddonManager::LoadedCount(), AddonManager::Count());

	if (ModPacks::IssueCount() > 0)
		UiText::Warn("%d problem(s) need attention. The mods marked (!) say why.", ModPacks::IssueCount());

	for (const AddonManager::Record& record : AddonManager::All())
	{
		if (!record.error.empty())
			UiText::Warn("%s: %s.", record.manifest.name.c_str(), record.error.c_str());
	}
}

void MainWindow::DrawAddonsSection()
{
	const Cards::Scope card("##addons");
	if (!card)
		return;

	LauncherTitle("Add-ons", WindowType_Addons);
	Description("Extra features in MBTL-IM\\Addons, like GekkoNet rollback. Each one has its own settings.");
	UiText::Good("%d of %d add-on(s) loaded.", AddonManager::LoadedCount(),
		static_cast<int>(AddonManager::All().size()));

	for (const AddonManager::Record& record : AddonManager::All())
	{
		if (!record.error.empty())
			UiText::Warn("%s: %s.", record.manifest.name.c_str(), record.error.c_str());
	}
}

void MainWindow::DrawAddonButtons()
{
	for (const AddonHostTable::MenuButton& button : AddonHostTable::MenuButtons())
	{
		const Cards::Scope card(("##addon_" + button.id).c_str());
		if (!card)
			continue;

		if (Cards::TitleWithToggle(button.label.c_str(), button.isOpen != nullptr && button.isOpen(button.user)))
			button.onToggle(button.user);

		Description(button.summary.c_str());
	}
}

void MainWindow::DrawLogSection()
{
	const Cards::Scope card("##log");
	if (!card)
		return;

	LauncherTitle("Log", WindowType_Log);
	DrawLogCounts();

	const bool forced = IsLoggingForced();
	bool logging = forced || LoggerEnabled();

	ImGui::BeginDisabled(forced);
	if (ImGui::Checkbox("Write the mod's log", &logging))
		SetLogging(logging);
	ImGui::EndDisabled();

	Description(forced ? "Always on in this build."
		: "Keeps the full log in MBTL-IM\\Logs. Turn it on before sending a bug report.");
}

void MainWindow::DrawDebugViewSection()
{
	const Cards::Scope card("##debugView");
	if (!card)
		return;

	LauncherTitle("Debug view", WindowType_Debug);
	Description("Resolved anchors, raw game state readouts and diagnostics.");
	UiText::Muted("Hotkey: %s", Hotkeys::Describe(Hotkeys::Action_ToggleDebug));
}
