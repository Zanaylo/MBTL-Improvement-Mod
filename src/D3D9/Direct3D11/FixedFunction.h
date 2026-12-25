#pragma once

#include "D3D9/Direct3D11/PipelineState.h"
#include "D3D9/Direct3D11/ShaderTranslator.h"

#include <cstdint>

namespace Device11
{
	namespace FixedFunction
	{
		struct VertexKey
		{
			uint8_t transformed = 0;
			uint8_t texcoords[kStages] = {};
		};

		struct PixelStage
		{
			uint8_t colourOp = 0;
			uint8_t colourArguments[3] = {};
			uint8_t alphaOp = 0;
			uint8_t alphaArguments[3] = {};
			uint8_t result = 0;
			uint8_t hasTexture = 0;
		};

		struct PixelKey
		{
			PixelStage stages[kStages] = {};
			uint8_t addsSpecular = 0;
		};

		VertexKey VertexKeyOf(const PipelineState& state);
		PixelKey PixelKeyOf(const PipelineState& state);
		TranslatedShader VertexSource(const VertexKey& key);
		TranslatedShader PixelSource(const PixelKey& key);
	}
}
