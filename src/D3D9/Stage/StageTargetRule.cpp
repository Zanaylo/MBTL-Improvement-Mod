#include "D3D9/Stage/StageTargetRule.h"

#include "Performance/StageResolution.h"

bool StageTargetRule::IsStageTarget(UINT width, UINT height, D3DFORMAT format, D3DFORMAT backBufferFormat)
{
	if (width != StageResolution::kGameWidth || height != StageResolution::kGameHeight)
		return false;

	return format != D3DFMT_X8R8G8B8 && format != backBufferFormat;
}

LONG StageTargetRule::Scale(LONG value, float scale)
{
	return static_cast<LONG>(static_cast<float>(value) * scale + (value < 0 ? -0.5f : 0.5f));
}
