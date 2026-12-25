#include "Training/ClashBox.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"

namespace {

namespace Chara = GameOffsets::Meter::Chara;
namespace Objects = GameOffsets::Objects;

struct Rect
{
	int16_t x1;
	int16_t y1;
	int16_t x2;
	int16_t y2;
};

bool ReadCatchBox(uintptr_t chara, int& outIndex)
{
	int16_t number = 0;
	int32_t time = 0;

	if (!TryRead(chara + Chara::kCatchTime, time) || time <= 0)
		return false;

	if (!TryRead(chara + Chara::kCatchBox, number) || number < 0)
		return false;

	outIndex = Objects::kFirstEtcBox + (number < Objects::kLastEtcNumber ? number : Objects::kLastEtcNumber);
	return true;
}

bool HasArea(uintptr_t frame, int index)
{
	uint8_t count = 0;
	uint32_t list = 0;
	uint32_t box = 0;
	Rect rect = {};

	if (!TryRead(frame + Objects::kFrameNormalCount, count) || index >= count)
		return false;

	if (!TryRead(frame + Objects::kFrameNormalBoxes, list) || list == 0)
		return false;

	if (!TryRead(list + index * sizeof(uint32_t), box) || box == 0 || !TryRead(box, rect))
		return false;

	return rect.x1 != rect.x2 && rect.y1 != rect.y2;
}

}

bool ClashBox::IsLive(uintptr_t chara)
{
	if (chara == 0)
		return false;

	int16_t hitstop = 0;
	uint32_t frame = 0;
	int index = 0;

	if (!TryRead(chara + Chara::kHitstop, hitstop) || hitstop != 0)
		return false;

	if (!ReadCatchBox(chara, index) || !TryRead(chara + Objects::kFrame, frame) || frame == 0)
		return false;

	return HasArea(frame, index);
}
