#include "Overlay/Hud/TakeoverHud.h"

#include "D3D9/DeviceHooks.h"
#include "D3D9/GameFont.h"
#include "D3D9/QuadRenderer.h"
#include "Game/GameOffsets.h"
#include "Replay/ReplayPlayback.h"
#include "Replay/ReplayTakeover.h"

#include <cstdint>

namespace {

constexpr float kDesignWidth = 1280.0f;
constexpr float kDesignHeight = 720.0f;
constexpr float kTextHeight = 24.0f;
constexpr float kPadding = 8.0f;
constexpr float kPlateHeight = 28.0f;
constexpr float kPlateOffset = 2.0f;

constexpr float kStandbyTextY = 200.0f;
constexpr float kActiveTextY = 560.0f;
constexpr float kActiveRight = 1216.0f;

constexpr float kBarX = 550.0f;
constexpr float kBarY = 230.0f;
constexpr float kBarWidth = 180.0f;
constexpr float kBarHeight = 2.0f;
constexpr float kBarBlack = 2.0f;
constexpr float kBarWhite = 4.0f;

constexpr uint32_t kPlate = 0x96000000;
constexpr uint32_t kWhite = 0xFFFFFFFF;
constexpr uint32_t kBlack = 0xFF000000;

bool g_fontTried = false;

struct Canvas
{
	float scaleX = 1.0f;
	float scaleY = 1.0f;
	float textScale = 1.0f;

	void Rect(float x, float y, float width, float height, uint32_t colour) const
	{
		QuadRenderer::FillRect(x * scaleX, y * scaleY, width * scaleX, height * scaleY, colour);
	}

	void Label(const char* text, float x, float y, float width) const
	{
		Rect(x - kPadding, y - kPlateOffset, width + 2.0f * kPadding, kPlateHeight, kPlate);
		GameFont::Draw(text, x * scaleX, y * scaleY, textScale, kWhite);
	}

	float WidthOf(const char* text) const
	{
		return GameFont::MeasureWidth(text, textScale) / scaleX;
	}
};

void DrawFrame(const Canvas& canvas, float border, uint32_t colour)
{
	canvas.Rect(kBarX - border, kBarY - border, kBarWidth + 2.0f * border, kBarHeight + 2.0f * border, colour);
}

void DrawBar(const Canvas& canvas, int left)
{
	DrawFrame(canvas, kBarWhite, kWhite);
	DrawFrame(canvas, kBarBlack, kBlack);
	canvas.Rect(kBarX, kBarY, kBarWidth * static_cast<float>(left) / TakeoverSession::kLeadInFrames, kBarHeight, kWhite);
}

void DrawStandby(const Canvas& canvas, const TakeoverSession& session)
{
	const char* const text = session.IsPlus() ? "Replay Assist Plus: Standby" : "Replay Assist: Standby";
	const float width = canvas.WidthOf(text);

	canvas.Label(text, (kDesignWidth - width) * 0.5f, kStandbyTextY, width);
	DrawBar(canvas, session.LeadInLeft());
}

void DrawActive(const Canvas& canvas, const TakeoverSession& session)
{
	const char* const text = session.IsPlus() ? "Replay Assist Plus: Active" : "Replay Assist: Active";
	const float width = canvas.WidthOf(text);

	canvas.Label(text, kActiveRight - width, kActiveTextY, width);
}

bool LoadFont(IDirect3DDevice9* device)
{
	if (!g_fontTried && !GameFont::IsLoaded())
	{
		g_fontTried = true;
		GameFont::Load(device, GameOffsets::Meter::kFontPath);
	}

	return GameFont::IsLoaded() && GameFont::GetLineHeight() > 0.0f;
}

void Render(IDirect3DDevice9* device)
{
	const TakeoverSession& session = ReplayTakeover::Session();

	if (!session.IsRunning() || device == nullptr || ReplayPlayback::IsPaused() || !LoadFont(device))
		return;

	const D3DPRESENT_PARAMETERS& present = DeviceHooks::GetPresentParameters();

	if (present.BackBufferWidth == 0 || present.BackBufferHeight == 0 || !QuadRenderer::Begin(device))
		return;

	Canvas canvas;
	canvas.scaleX = static_cast<float>(present.BackBufferWidth) / kDesignWidth;
	canvas.scaleY = static_cast<float>(present.BackBufferHeight) / kDesignHeight;
	canvas.textScale = kTextHeight * canvas.scaleY / GameFont::GetLineHeight();

	if (session.IsStandby())
		DrawStandby(canvas, session);
	else
		DrawActive(canvas, session);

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

IDeviceListener* TakeoverHud::Listener()
{
	return &g_listener;
}
