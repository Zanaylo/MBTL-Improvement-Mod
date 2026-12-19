#include "Overlay/Hud/HealthReadout.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/GameFont.h"
#include "D3D9/QuadRenderer.h"
#include "Game/GameOffsets.h"
#include "Training/GameState.h"
#include "Training/PlayerHealth.h"
#include "Training/Players.h"

#include <cstdint>
#include <cstdio>

namespace {

constexpr float kBarOuter = 0.085f;
constexpr float kBarTop = 0.072f;
constexpr float kBarBottom = 0.094f;
constexpr float kFillHeight = 0.90f;
constexpr float kInset = 0.45f;

constexpr uint32_t kText = 0xFFFFFFFF;
constexpr uint32_t kRecoverable = 0xFFFF9696;
constexpr uint32_t kShadow = 0xF0000000;

bool g_fontTried = false;

float RequestedScale()
{
	const int percent = g_settings.healthValuesScale;
	if (percent < 25)
		return 0.25f;
	if (percent > 400)
		return 4.0f;
	return percent / 100.0f;
}

void DrawShadowed(const char* text, float x, float y, float scale, float thickness, uint32_t colour)
{
	GameFont::Draw(text, x - thickness, y, scale, kShadow);
	GameFont::Draw(text, x + thickness, y, scale, kShadow);
	GameFont::Draw(text, x, y - thickness, scale, kShadow);
	GameFont::Draw(text, x, y + thickness, scale, kShadow);
	GameFont::Draw(text, x, y, scale, colour);
}

void DrawSide(int player, float width, float barHeight, float scale, float y)
{
	PlayerHealth::Health health = {};
	if (!PlayerHealth::Read(Players::Chara(player), health))
		return;

	char line[64] = {};
	const int red = health.trailing - health.current;
	if (red > 0)
		sprintf_s(line, "%d / %d (+%d)", health.current, health.max, red);
	else
		sprintf_s(line, "%d / %d", health.current, health.max);

	const float inset = barHeight * kInset;
	const float nudge = static_cast<float>(g_settings.healthValuesX);
	const float thickness = barHeight * 0.07f;
	const uint32_t colour = red > 0 ? kRecoverable : kText;

	if (player == 0)
	{
		DrawShadowed(line, width * kBarOuter + inset + nudge, y, scale, thickness, colour);
		return;
	}

	const float right = width * (1.0f - kBarOuter) - inset - nudge;
	DrawShadowed(line, right - GameFont::MeasureWidth(line, scale), y, scale, thickness, colour);
}

void EnsureFont(IDirect3DDevice9* device)
{
	if (g_fontTried || GameFont::IsLoaded())
		return;

	g_fontTried = true;
	GameFont::Load(device, GameOffsets::Meter::kFontPath);
}

void Render(IDirect3DDevice9* device)
{
	if (g_settings.streamerMode || !HealthReadout::IsVisible() || device == nullptr || !GameState::AllowsTrainingTools())
		return;

	EnsureFont(device);
	if (!GameFont::IsLoaded())
		return;

	const float lineHeight = GameFont::GetLineHeight();
	if (lineHeight <= 0.0f)
		return;

	const D3DPRESENT_PARAMETERS& present = DeviceHooks::GetPresentParameters();
	if (present.BackBufferWidth == 0 || present.BackBufferHeight == 0)
		return;

	if (!QuadRenderer::Begin(device))
		return;

	const float width = static_cast<float>(present.BackBufferWidth);
	const float height = static_cast<float>(present.BackBufferHeight);
	const float barHeight = (kBarBottom - kBarTop) * height;
	const float target = barHeight * kFillHeight * RequestedScale();
	const float scale = target / lineHeight;
	const float y = kBarTop * height + (barHeight - target) * 0.5f + static_cast<float>(g_settings.healthValuesY);

	DrawSide(0, width, barHeight, scale, y);
	DrawSide(1, width, barHeight, scale, y);

	QuadRenderer::End();
}

class ListenerImpl final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9* device) override
	{
		Render(device);
	}
};

ListenerImpl g_listener;

}

IDeviceListener* HealthReadout::Listener()
{
	return &g_listener;
}

bool HealthReadout::IsVisible()
{
	return g_settings.showHealthValues;
}

void HealthReadout::SetVisible(bool visible)
{
	g_settings.showHealthValues = visible;
	Settings::SaveBool("Training", "ShowHealthValues", visible);
}
