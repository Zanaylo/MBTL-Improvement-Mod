#pragma once

#include <d3d9.h>

namespace StageTargetRule
{
	bool IsStageTarget(UINT width, UINT height, D3DFORMAT format, D3DFORMAT backBufferFormat);
	LONG Scale(LONG value, float scale);
}
