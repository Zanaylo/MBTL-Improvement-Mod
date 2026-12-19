#include "Core/PointerRule.h"

int PointerRule::Answer(BOOL show, ShowCursor_t original)
{
	if (!show || original == nullptr)
		return kAnswerHidden;

	return original(TRUE);
}

bool PointerRule::Restore(ShowCursor_t original)
{
	if (original == nullptr)
		return false;

	for (int i = 0; i < kMostShows; ++i)
	{
		if (original(TRUE) >= 0)
			return true;
	}

	return false;
}

bool PointerRule::DrawsModPointer(OverlayPointer mode, bool fullscreen, bool wrapper, bool windowsPointerKept)
{
	if (mode != OverlayPointer::Automatic)
		return mode == OverlayPointer::Mod;

	if (wrapper)
		return true;

	return fullscreen && !windowsPointerKept;
}

float PointerRule::BackBufferScale(unsigned backBuffer, long client, long monitor, bool exclusive)
{
	const long shown = exclusive ? monitor : client;

	if (shown <= 0)
		return 1.0f;

	return static_cast<float>(backBuffer) / static_cast<float>(shown);
}

bool PointerRule::MapMonitorPoint(POINT cursor, const RECT& monitor, float displayWidth, float displayHeight,
	float& outX, float& outY)
{
	const long width = monitor.right - monitor.left;
	const long height = monitor.bottom - monitor.top;

	if (width <= 0 || height <= 0)
		return false;

	if (cursor.x < monitor.left || cursor.x >= monitor.right || cursor.y < monitor.top || cursor.y >= monitor.bottom)
		return false;

	outX = static_cast<float>(cursor.x - monitor.left) * displayWidth / static_cast<float>(width);
	outY = static_cast<float>(cursor.y - monitor.top) * displayHeight / static_cast<float>(height);
	return true;
}
