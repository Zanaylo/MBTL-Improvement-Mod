#include "Overlay/Window/DirectXPanel.h"

#include "Core/interfaces.h"
#include "D3D9/Direct3D11/Direct3D11.h"
#include "D3D9/Direct3D12/Direct3D12.h"
#include "D3D9/Direct3D12/Presenter.h"
#include "D3D9/Direct3D12/RendererChoice.h"
#include "D3D9/WrapperRuntime.h"
#include "Overlay/UiText.h"

#include <Windows.h>
#include <imgui.h>

using UiText::Good;
using UiText::Help;
using UiText::Muted;
using UiText::Warn;

namespace {

constexpr DWORD kRateWindowMs = 1000;

double PredictedPerSecond()
{
	static DWORD s_measuredAt = 0;
	static long s_count = 0;
	static double s_rate = 0.0;

	const DWORD now = GetTickCount();
	const DWORD elapsed = now - s_measuredAt;
	if (elapsed < kRateWindowMs)
		return s_rate;

	const long count = Presenter::PredictedCount();
	s_rate = s_measuredAt == 0 ? 0.0 : (count - s_count) * 1000.0 / elapsed;
	s_count = count;
	s_measuredAt = now;
	return s_rate;
}

void DrawPredictionState(bool running)
{
	if (!running)
	{
		Muted("Needs Direct3D 12.");
		return;
	}

	if (!Presenter::ScreenOutrunsTicks())
	{
		Muted("Your screen runs at %d Hz. Predicted frames need more than 60 Hz.", Presenter::RefreshRate());
		return;
	}

	if (!g_settings.predictFrames)
		return;

	if (Presenter::PredictionFailed())
	{
		Warn("Could not start on this graphics card.");
		return;
	}

	Good("%.0f predicted frames a second on a %d Hz screen.", PredictedPerSecond(), Presenter::RefreshRate());
}

void DrawPredictedFrames(bool running)
{
	ImGui::SeparatorText("Predicted frames");
	ImGui::BeginDisabled(!running);

	if (ImGui::Checkbox("Predict frames above 60 Hz", &g_settings.predictFrames))
		Settings::SaveInt("Video", "PredictFrames", g_settings.predictFrames ? 1 : 0);

	ImGui::EndDisabled();

	Help("The game makes 60 frames a second. On a faster screen this fills the refreshes in between with the last "
		"frame moved ahead: characters, effects and camera. The game and your inputs do not change. Edges can shimmer "
		"in fast scenes.\n\nNeeds Direct3D 12. Game default: off.");
	DrawPredictionState(running);
}

using RendererChoice::Renderer;

Renderer RunningRenderer()
{
	if (Direct3D12::IsRunning())
		return Renderer::Direct3D12;

	return Direct3D11::IsRunning() ? Renderer::Direct3D11 : Renderer::Direct3D9;
}

const char* StatusOf(Renderer renderer)
{
	switch (renderer)
	{
	case Renderer::Direct3D11:
		return Direct3D11::StatusText();
	case Renderer::Direct3D12:
		return Direct3D12::StatusText();
	default:
		return "Running on Direct3D 9.";
	}
}

void DrawChoice(Renderer chosen, Renderer renderer, const char* label)
{
	if (ImGui::RadioButton(label, chosen == renderer))
		WrapperRuntime::UseRenderer(renderer);
}

}

void DirectXPanel::Draw()
{
	ImGui::Spacing();
	ImGui::SeparatorText("Renderer");

	const Renderer chosen = RendererChoice::Parse(g_settings.renderer);
	const Renderer running = RunningRenderer();

	DrawChoice(chosen, Renderer::Direct3D9, "Direct3D 9 (Native)");
	DrawChoice(chosen, Renderer::Direct3D11, "Direct3D 11 (test)");
	DrawChoice(chosen, Renderer::Direct3D12, "Direct3D 12 (test)");

	Help("What draws the game. Direct3D 11 and 12 can show frames sooner in a window. Fullscreen becomes a borderless "
		"window. Both turn DXVK and dgVoodoo off, and neither needs extra files.\n\nRestart the game to apply. "
		"Game default: Direct3D 9.");

	if (chosen != running)
		Warn("Restart the game to apply.");

	if (running == Renderer::Direct3D9)
		Muted("%s", StatusOf(chosen));
	else
		Good("%s", StatusOf(running));

	DrawPredictedFrames(running == Renderer::Direct3D12);

	if (running != Renderer::Direct3D12)
		return;

	ImGui::SeparatorText("Active now");
	Muted("%s", Presenter::StatusText());
	Muted("%s", Presenter::StatsText().c_str());
}
