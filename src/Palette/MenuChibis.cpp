#include "Palette/MenuChibis.h"

#include "Game/GameOffsets.h"
#include "Game/Menus/MenuChibiMap.h"
#include "Game/SceneWatch.h"
#include "Palette/ChibiPaint.h"
#include "Palette/LocalOutfit.h"
#include "Palette/RoomChibis.h"

namespace {

constexpr int kCheckFrames = 30;

struct Widget
{
	ChibiPaint::Chibi chibi = {};
	int picked = -1;
};

Widget g_widgets[MenuChibiMap::kMostWidgets];
int g_frame = 0;

}

void MenuChibis::Install()
{
	MenuChibiMap::Initialize();
}

void MenuChibis::OnFrame()
{
	if (SceneWatch::Current() != GameOffsets::MainMenu::kSceneNetwork)
		return;

	const bool check = ++g_frame % kCheckFrames == 0;

	for (int i = 0; i < MenuChibiMap::Count(); ++i)
	{
		ChibiHolder::Holder holder = {};

		if (!MenuChibiMap::Read(i, holder))
			continue;

		Widget& widget = g_widgets[i];
		const bool refresh = check || holder.picked != widget.picked;
		widget.picked = holder.picked;

		if (refresh && holder.avatars[0].active && !RoomChibis::ShowsUs())
			LocalOutfit::RefreshShared(holder.picked);

		ChibiPaint::Paint(widget.chibi, holder, &LocalOutfit::Current(), check);
	}
}
