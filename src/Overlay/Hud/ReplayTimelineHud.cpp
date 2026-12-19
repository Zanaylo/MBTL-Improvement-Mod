#include "Overlay/Hud/ReplayTimelineHud.h"

#include "Core/interfaces.h"
#include "Overlay/Hud/HudCanvas.h"
#include "Replay/ReplayTakeover.h"
#include "Replay/ReplayTimelineWatch.h"

#include <cstdint>
#include <cstdio>

namespace {

constexpr int kWidth = 1000;
constexpr float kX = 140.0f;
constexpr float kY = 550.0f;
constexpr float kHeight = 6.0f;
constexpr float kTimeY = 560.0f;
constexpr float kMarkWidth = 1.0f;

constexpr uint32_t kTrack = 0x64FFFFFF;
constexpr uint32_t kTrackOutline = 0x96000000;
constexpr uint32_t kWhite = 0xFFFFFFFF;
constexpr uint32_t kBlack = 0xFF000000;

constexpr int kFramesPerSecond = 60;
constexpr int kSecondsPerMinute = 60;

void DrawTime(const HudCanvas& canvas, int frames, float centre)
{
	const int seconds = frames / kFramesPerSecond;
	char text[16] = {};
	sprintf_s(text, "%02d:%02d", seconds / kSecondsPerMinute, seconds % kSecondsPerMinute);

	canvas.Text(text, centre - canvas.WidthOf(text) * 0.5f, kTimeY, kWhite);
}

void DrawTimeline(const HudCanvas& canvas, const ReplayTimeline& timeline, int frames)
{
	const float played = static_cast<float>(timeline.WidthAt(frames, kWidth));

	canvas.Outline(kX, kY, kWidth, kHeight, kTrackOutline);
	canvas.Rect(kX, kY, kWidth, kHeight, kTrack);
	canvas.Outline(kX, kY, played, kHeight, kBlack);
	canvas.Rect(kX, kY, played, kHeight, kWhite);

	for (int round = 0; round + 1 < timeline.Rounds(); ++round)
		canvas.Rect(kX + timeline.MarkAfter(round, kWidth), kY, kMarkWidth, kHeight, kBlack);

	DrawTime(canvas, frames, kX + played);
}

void Render(IDirect3DDevice9* device)
{
	if (g_settings.streamerMode || !ReplayTimelineWatch::IsShown() || ReplayTakeover::Session().IsRunning())
		return;

	const HudCanvas canvas(device);

	if (canvas)
		DrawTimeline(canvas, ReplayTimelineWatch::Timeline(), ReplayTimelineWatch::FramesPlayed());
}

class ListenerImpl final : public IDeviceListener
{
public:
	void OnPresent(IDirect3DDevice9* device) override
	{
		Render(device);
		ReplayTimelineWatch::OnPresent();
	}
};

ListenerImpl g_listener;

}

IDeviceListener* ReplayTimelineHud::Listener()
{
	return &g_listener;
}
