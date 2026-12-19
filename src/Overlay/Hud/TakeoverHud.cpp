#include "Overlay/Hud/TakeoverHud.h"

#include "Core/interfaces.h"
#include "Overlay/Hud/HudCanvas.h"
#include "Replay/ReplayPlayback.h"
#include "Replay/ReplayTakeover.h"

#include <cstdint>

namespace {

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

void DrawLabel(const HudCanvas& canvas, const char* text, float x, float y, float width)
{
	canvas.Rect(x - kPadding, y - kPlateOffset, width + 2.0f * kPadding, kPlateHeight, kPlate);
	canvas.Text(text, x, y, kWhite);
}

void DrawFrame(const HudCanvas& canvas, float border, uint32_t colour)
{
	canvas.Rect(kBarX - border, kBarY - border, kBarWidth + 2.0f * border, kBarHeight + 2.0f * border, colour);
}

void DrawBar(const HudCanvas& canvas, int left)
{
	DrawFrame(canvas, kBarWhite, kWhite);
	DrawFrame(canvas, kBarBlack, kBlack);
	canvas.Rect(kBarX, kBarY, kBarWidth * static_cast<float>(left) / TakeoverSession::kLeadInFrames, kBarHeight, kWhite);
}

void DrawStandby(const HudCanvas& canvas, const TakeoverSession& session)
{
	const char* const text = session.IsPlus() ? "Replay Assist Plus: Standby" : "Replay Assist: Standby";
	const float width = canvas.WidthOf(text);

	DrawLabel(canvas, text, (HudCanvas::kDesignWidth - width) * 0.5f, kStandbyTextY, width);
	DrawBar(canvas, session.LeadInLeft());
}

void DrawActive(const HudCanvas& canvas, const TakeoverSession& session)
{
	const char* const text = session.IsPlus() ? "Replay Assist Plus: Active" : "Replay Assist: Active";
	const float width = canvas.WidthOf(text);

	DrawLabel(canvas, text, kActiveRight - width, kActiveTextY, width);
}

void Render(IDirect3DDevice9* device)
{
	if (g_settings.streamerMode)
		return;

	const TakeoverSession& session = ReplayTakeover::Session();

	if (!session.IsRunning() || ReplayPlayback::IsPaused())
		return;

	const HudCanvas canvas(device);

	if (!canvas)
		return;

	if (session.IsStandby())
		DrawStandby(canvas, session);
	else
		DrawActive(canvas, session);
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
