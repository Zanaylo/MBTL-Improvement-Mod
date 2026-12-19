#include "Overlay/WindowContainer/WindowContainer.h"

#include "Core/info.h"
#include "Overlay/Window/AddonsWindow.h"
#include "Overlay/Window/DebugWindow.h"
#include "Overlay/Window/DummyScriptGuideWindow.h"
#include "Overlay/Window/FrameMeterLegendWindow.h"
#include "Overlay/Window/HitboxLegendWindow.h"
#include "Overlay/Window/HitboxOverlay.h"
#include "Overlay/Window/LogWindow.h"
#include "Overlay/Window/MainWindow.h"
#include "Overlay/Window/ModsWindow.h"
#include "Overlay/Window/MusicWindow.h"
#include "Overlay/Window/NetplayWindow.h"
#include "Overlay/Window/PaletteLibraryWindow.h"
#include "Overlay/Window/PaletteWindow.h"
#include "Overlay/Window/PerformanceWindow.h"
#include "Overlay/Window/PlayerControlWindow.h"
#include "Overlay/Window/ReplaysWindow.h"
#include "Overlay/Window/StageFieldsWindow.h"
#include "Overlay/Window/StagesWindow.h"
#include "Overlay/Window/UpdateNotifierWindow.h"

namespace {

constexpr ImGuiWindowFlags kOverlayFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
	ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoInputs |
	ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
	ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBackground;

}

WindowContainer::WindowContainer()
{
	m_windows[WindowType_Main] = std::make_unique<MainWindow>(MBTL_IM_NAME " " MBTL_IM_VERSION, true, *this);
	m_windows[WindowType_HitboxOverlay] = std::make_unique<HitboxOverlay>("##hitboxoverlay", false, kOverlayFlags);
	m_windows[WindowType_Mods] = std::make_unique<ModsWindow>("Mods", true);
	m_windows[WindowType_Addons] = std::make_unique<AddonsWindow>("Add-ons", true);
	m_windows[WindowType_Netplay] = std::make_unique<NetplayWindow>("Netplay", true);
	m_windows[WindowType_Stages] = std::make_unique<StagesWindow>("Stages", true);
	m_windows[WindowType_StageFields] = std::make_unique<StageFieldsWindow>("Advanced###stagefields", true);
	m_windows[WindowType_Music] = std::make_unique<MusicWindow>("Music", true);
	m_windows[WindowType_Replays] = std::make_unique<ReplaysWindow>("Replays", true);
	m_windows[WindowType_Performance] = std::make_unique<PerformanceWindow>("Performance", true);
	m_windows[WindowType_Debug] = std::make_unique<DebugWindow>("Debug", true);
	m_windows[WindowType_FrameMeterLegend] = std::make_unique<FrameMeterLegendWindow>("Frame meter information", true);
	m_windows[WindowType_HitboxLegend] = std::make_unique<HitboxLegendWindow>("Hitbox information", true);
	m_windows[WindowType_Palette] = std::make_unique<PaletteWindow>("Palette editor", true);
	m_windows[WindowType_PaletteLibrary] = std::make_unique<PaletteLibraryWindow>("Palette library", true);
	m_windows[WindowType_UpdateNotifier] = std::make_unique<UpdateNotifierWindow>("Update available", true);
	m_windows[WindowType_Log] = std::make_unique<LogWindow>("Log", true);
	m_windows[WindowType_PlayerControl] = std::make_unique<PlayerControlWindow>("Player control", true);
	m_windows[WindowType_DummyScriptGuide] = std::make_unique<DummyScriptGuideWindow>("Dummy script guide", true);
}

void WindowContainer::UpdateAll()
{
	for (const std::unique_ptr<IWindow>& window : m_windows)
		window->Update();
}

bool WindowContainer::AnyWindowOpen() const
{
	for (const std::unique_ptr<IWindow>& window : m_windows)
	{
		if (window->IsOpen())
			return true;
	}

	return false;
}

bool WindowContainer::AnyInteractiveWindowOpen() const
{
	for (const std::unique_ptr<IWindow>& window : m_windows)
	{
		if (window->IsOpen() && window->IsInteractive())
			return true;
	}

	return false;
}

void WindowContainer::CloseInteractive()
{
	for (const std::unique_ptr<IWindow>& window : m_windows)
	{
		if (window->IsOpen() && window->IsInteractive())
			window->Close();
	}
}

IWindow* WindowContainer::GetWindow(WindowType type) const
{
	if (type < 0 || type >= WindowType_COUNT)
		return nullptr;

	return m_windows[type].get();
}

void WindowContainer::Toggle(WindowType type) const
{
	IWindow* const window = GetWindow(type);

	if (window != nullptr)
		window->Toggle();
}
