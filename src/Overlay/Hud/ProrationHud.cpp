#include "Overlay/Hud/ProrationHud.h"

#include "Core/Settings.h"
#include "Core/interfaces.h"
#include "Core/utils.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/GameFont.h"
#include "D3D9/QuadRenderer.h"
#include "Game/GameOffsets.h"
#include "Training/BattleMap.h"
#include "Training/GameState.h"

#include <cstdint>
#include <cstdio>

namespace {

namespace Meter = GameOffsets::Meter;

constexpr float kDesignWidth = 1280.0f;
constexpr float kDesignHeight = 720.0f;
constexpr float kBoxLeft = 456.0f;
constexpr float kBoxTop = 196.0f;
constexpr float kBoxWidth = 368.0f;
constexpr float kBoxHeight = 96.0f;
constexpr float kPadX = 12.0f;
constexpr float kTitlePixels = 14.0f;
constexpr float kBodyPixels = 15.0f;
constexpr int kFullRate = 100;

constexpr uint32_t kFill = 0xC8101420;
constexpr uint32_t kEdge = 0xFF6088B8;
constexpr uint32_t kTitle = 0xFF9AC8F0;
constexpr uint32_t kLabel = 0xFFC8D2E0;
constexpr uint32_t kValue = 0xFFFFFFFF;
constexpr uint32_t kReduced = 0xFFFFB43C;
constexpr uint32_t kShadow = 0xE0000000;

struct ComboSnapshot
{
	bool active = false;
	int hits = 0;
	int rate = kFullRate;
	int secondRate = kFullRate;
	int damage = 0;
	int timer = 0;
};

ComboSnapshot g_lastSnapshot;
bool g_fontTried = false;

bool ReadCombo(int team, ComboSnapshot& out)
{
	const BattleAddresses& addresses = BattleMap::Addresses();
	if (addresses.combos == 0 || addresses.comboStride == 0)
		return false;

	const uintptr_t record = addresses.combos + static_cast<uintptr_t>(team) * addresses.comboStride;
	uint32_t active = 0;
	if (!TryRead(record + Meter::kComboActive, active))
		return false;

	if (active == 0)
		return false;

	uint32_t hits = 0;
	uint32_t rate = kFullRate;
	uint32_t secondRate = kFullRate;
	uint32_t damage = 0;
	uint32_t timer = 0;

	TryRead(record + Meter::kComboHits, hits);
	TryRead(record + Meter::kComboRate, rate);
	TryRead(record + Meter::kComboSecondRate, secondRate);
	TryRead(record + Meter::kComboDamage, damage);
	TryRead(record + Meter::kComboTimer, timer);

	out.active = true;
	out.hits = static_cast<int>(hits);
	out.rate = static_cast<int>(rate);
	out.secondRate = static_cast<int>(secondRate);
	out.damage = static_cast<int>(damage);
	out.timer = static_cast<int>(timer);
	return true;
}

void UpdateSnapshot()
{
	ComboSnapshot live;
	if (ReadCombo(1, live) || ReadCombo(0, live))
		g_lastSnapshot = live;
	else
		g_lastSnapshot.active = false;
}

void DrawShadowed(const char* text, float x, float y, float scale, uint32_t colour)
{
	GameFont::Draw(text, x + 1.0f, y + 1.0f, scale, kShadow);
	GameFont::Draw(text, x, y, scale, colour);
}

void DrawRight(const char* text, float rightX, float y, float scale, uint32_t colour)
{
	DrawShadowed(text, rightX - GameFont::MeasureWidth(text, scale), y, scale, colour);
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
	if (g_settings.streamerMode || !ProrationHud::IsVisible() || device == nullptr || !GameState::AllowsTrainingTools() || !GameState::IsTraining())
		return;

	if (GameState::IsGamePaused())
		return;

	EnsureFont(device);
	if (!GameFont::IsLoaded() || GameFont::GetLineHeight() <= 0.0f)
		return;

	UpdateSnapshot();

	const D3DPRESENT_PARAMETERS& present = DeviceHooks::GetPresentParameters();
	if (present.BackBufferWidth == 0 || present.BackBufferHeight == 0)
		return;

	if (!QuadRenderer::Begin(device))
		return;

	const float sx = static_cast<float>(present.BackBufferWidth) / kDesignWidth;
	const float sy = static_cast<float>(present.BackBufferHeight) / kDesignHeight;
	const float left = kBoxLeft * sx;
	const float top = kBoxTop * sy;
	const float width = kBoxWidth * sx;
	const float height = kBoxHeight * sy;

	QuadRenderer::FillRect(left, top, width, height, kFill);
	QuadRenderer::StrokeRect(left, top, width, height, sx > 1.0f ? sx : 1.0f, kEdge);

	const float titleScale = (kTitlePixels * sy) / GameFont::GetLineHeight();
	const float bodyScale = (kBodyPixels * sy) / GameFont::GetLineHeight();
	const float titleW = GameFont::MeasureWidth("Proration info.", titleScale);
	DrawShadowed("Proration info.", left + (width - titleW) * 0.5f, top + 6.0f * sy, titleScale, kTitle);

	const float colLabel = left + kPadX * sx;
	const float colMid = left + width * 0.52f;
	const float colRight = left + width - kPadX * sx;

	char buf[32] = {};
	const float row1 = top + 28.0f * sy;
	const float row2 = top + 50.0f * sy;
	const float row3 = top + 72.0f * sy;

	DrawShadowed("PRORATION", colLabel, row1, bodyScale, kLabel);
	sprintf_s(buf, "%d%%", g_lastSnapshot.rate);
	DrawRight(buf, colMid, row1, bodyScale, g_lastSnapshot.rate < kFullRate ? kReduced : kValue);
	sprintf_s(buf, "Next %d%%", g_lastSnapshot.secondRate);
	DrawRight(buf, colRight, row1, bodyScale, g_lastSnapshot.secondRate < kFullRate ? kReduced : kValue);

	DrawShadowed("COMBO", colLabel, row2, bodyScale, kLabel);
	sprintf_s(buf, "%d hit(s)", g_lastSnapshot.hits);
	DrawRight(buf, colMid, row2, bodyScale, kValue);
	sprintf_s(buf, "Timer %d", g_lastSnapshot.timer);
	DrawRight(buf, colRight, row2, bodyScale, kValue);

	DrawShadowed("DAMAGE", colLabel, row3, bodyScale, kLabel);
	sprintf_s(buf, "%d", g_lastSnapshot.damage);
	DrawRight(buf, colRight, row3, bodyScale, kValue);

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

IDeviceListener* ProrationHud::Listener()
{
	return &g_listener;
}

bool ProrationHud::IsVisible()
{
	return g_settings.showProration;
}

void ProrationHud::SetVisible(bool visible)
{
	g_settings.showProration = visible;
	Settings::SaveBool("Training", "ShowProration", visible);
}
