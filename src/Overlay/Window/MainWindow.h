#pragma once

#include "Overlay/Panels/TrainingPanel.h"
#include "Overlay/Window/ConfigPanel.h"
#include "Overlay/Window/IWindow.h"
#include "Overlay/WindowContainer/WindowType.h"

struct IDirect3DTexture9;
class WindowContainer;

class MainWindow : public IWindow
{
public:
	MainWindow(const std::string& title, bool closable, const WindowContainer& windows);
	~MainWindow() override;

protected:
	void BeforeDraw() override;
	void Draw() override;
	bool GrowsToFitContent() const override { return true; }

private:
	void EnsureLogo();
	void ReleaseLogo();

	void DrawBanner();
	void DrawTabs();

	void DrawTrainingTab();
	void DrawVisualsTab();
	void DrawAudioTab();
	void DrawOnlineTab();
	void DrawModTab();
	void DrawDebugTab();
	void DrawConfigTab();

	void DrawPalettesSection();
	void DrawPaletteLibrarySection();
	void DrawPaletteChooser(int player);
	void DrawPaletteOptions();
	void DrawPerformanceSection();
	void DrawStagesSection();
	void DrawMusicSection();
	void DrawOnlineSection();
	void DrawReplaysSection();
	void DrawModsSection();
	void DrawAddonsSection();
	void DrawAddonButtons();
	void DrawLogSection();
	void DrawDebugViewSection();

	IWindow* LauncherTitle(const char* title, WindowType type) const;

	const WindowContainer& m_windows;
	TrainingPanel m_training;
	ConfigPanel m_config;
	IDirect3DTexture9* m_logo = nullptr;
	bool m_logoTried = false;
};
