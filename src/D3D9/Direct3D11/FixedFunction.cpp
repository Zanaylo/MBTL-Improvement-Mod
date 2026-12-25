#include "D3D9/Direct3D11/FixedFunction.h"

#include "Core/utils.h"
#include "D3D9/Direct3D11/Notices.h"

namespace {

using namespace Device11;
using namespace Device11::FixedFunction;

constexpr DWORD kCoordinateSetMask = 0xFFFF;
constexpr int kFirstCoordinate = 2;

std::string Argument(uint8_t argument, UINT stage, bool alpha)
{
	std::string value;

	switch (argument & D3DTA_SELECTMASK)
	{
	case D3DTA_DIFFUSE: value = "diffuse"; break;
	case D3DTA_CURRENT: value = "current"; break;
	case D3DTA_TEXTURE: value = Formatted("texel%u", stage); break;
	case D3DTA_TFACTOR: value = "textureFactor"; break;
	case D3DTA_SPECULAR: value = "specular"; break;
	case D3DTA_TEMP: value = "temporary"; break;
	default:
		ReportOnce("a per-stage constant in the fixed pipeline");
		value = "(float4)0.0";
	}

	value = alpha || (argument & D3DTA_ALPHAREPLICATE) != 0 ? value + ".aaaa" : value;
	return (argument & D3DTA_COMPLEMENT) != 0 ? "(1.0 - " + value + ")" : value;
}

std::string Operation(uint8_t operation, UINT stage, const std::string& a, const std::string& b, const std::string& c)
{
	const std::string texel = Formatted("texel%u.a", stage);

	switch (operation)
	{
	case D3DTOP_SELECTARG1: return a;
	case D3DTOP_SELECTARG2: return b;
	case D3DTOP_MODULATE: return a + " * " + b;
	case D3DTOP_MODULATE2X: return a + " * " + b + " * 2.0";
	case D3DTOP_MODULATE4X: return a + " * " + b + " * 4.0";
	case D3DTOP_ADD: return a + " + " + b;
	case D3DTOP_ADDSIGNED: return a + " + " + b + " - 0.5";
	case D3DTOP_ADDSIGNED2X: return "(" + a + " + " + b + " - 0.5) * 2.0";
	case D3DTOP_SUBTRACT: return a + " - " + b;
	case D3DTOP_ADDSMOOTH: return a + " + " + b + " * (1.0 - " + a + ")";
	case D3DTOP_BLENDDIFFUSEALPHA: return "lerp(" + b + ", " + a + ", diffuse.a)";
	case D3DTOP_BLENDTEXTUREALPHA: return "lerp(" + b + ", " + a + ", " + texel + ")";
	case D3DTOP_BLENDFACTORALPHA: return "lerp(" + b + ", " + a + ", textureFactor.a)";
	case D3DTOP_BLENDCURRENTALPHA: return "lerp(" + b + ", " + a + ", current.a)";
	case D3DTOP_BLENDTEXTUREALPHAPM: return a + " + " + b + " * (1.0 - " + texel + ")";
	case D3DTOP_MODULATEALPHA_ADDCOLOR: return a + " + " + a + ".a * " + b;
	case D3DTOP_MODULATECOLOR_ADDALPHA: return a + " * " + b + " + " + a + ".a";
	case D3DTOP_MODULATEINVALPHA_ADDCOLOR: return a + " + (1.0 - " + a + ".a) * " + b;
	case D3DTOP_MODULATEINVCOLOR_ADDALPHA: return "(1.0 - " + a + ") * " + b + " + " + a + ".a";
	case D3DTOP_DOTPRODUCT3: return "(float4)(4.0 * dot(" + a + ".rgb - 0.5, " + b + ".rgb - 0.5))";
	case D3DTOP_MULTIPLYADD: return c + " + " + a + " * " + b;
	case D3DTOP_LERP: return "lerp(" + b + ", " + a + ", " + c + ")";
	default:
		ReportOnce("an operation of the fixed pipeline");
		return "current";
	}
}

std::string StageSource(const PixelStage& stage, UINT index)
{
	std::string colour[3];
	std::string alpha[3];

	for (int argument = 0; argument < 3; ++argument)
	{
		colour[argument] = Argument(stage.colourArguments[argument], index, false);
		alpha[argument] = Argument(stage.alphaArguments[argument], index, true);
	}

	const std::string texel = stage.hasTexture != 0
		? Formatted("Swizzled(%u, x%u.Sample(s%u, Nudged(%u, input.value%u.xy)))", index, index, index, index, kFirstCoordinate + index)
		: std::string("(float4)0.0");
	const std::string mixedColour = Operation(stage.colourOp, index, colour[1], colour[2], colour[0]);
	const std::string mixedAlpha = stage.colourOp == D3DTOP_DOTPRODUCT3 ? mixedColour
		: stage.alphaOp == D3DTOP_DISABLE ? std::string("current.aaaa")
		: Operation(stage.alphaOp, index, alpha[1], alpha[2], alpha[0]);
	const char* const target = stage.result == D3DTA_TEMP ? "temporary" : "current";

	return Formatted("\tconst float4 texel%u = %s;\n\t%s = saturate(float4((%s).rgb, (%s).a));\n", index, texel.c_str(), target,
		mixedColour.c_str(), mixedAlpha.c_str());
}

bool ReadsTexture(const DWORD* states)
{
	const DWORD operation = states[D3DTSS_COLOROP];
	const auto isTexture = [&](D3DTEXTURESTAGESTATETYPE argument) { return (states[argument] & D3DTA_SELECTMASK) == D3DTA_TEXTURE; };

	if (operation == D3DTOP_BLENDTEXTUREALPHA || operation == D3DTOP_BLENDTEXTUREALPHAPM)
		return true;

	if ((operation == D3DTOP_MULTIPLYADD || operation == D3DTOP_LERP) && isTexture(D3DTSS_COLORARG0))
		return true;

	return (operation != D3DTOP_SELECTARG2 && isTexture(D3DTSS_COLORARG1)) || (operation != D3DTOP_SELECTARG1 && isTexture(D3DTSS_COLORARG2));
}

PixelStage StageOf(const DWORD* states, bool hasTexture)
{
	PixelStage stage;
	stage.colourOp = static_cast<uint8_t>(states[D3DTSS_COLOROP]);
	stage.colourArguments[0] = static_cast<uint8_t>(states[D3DTSS_COLORARG0]);
	stage.colourArguments[1] = static_cast<uint8_t>(states[D3DTSS_COLORARG1]);
	stage.colourArguments[2] = static_cast<uint8_t>(states[D3DTSS_COLORARG2]);
	stage.alphaOp = static_cast<uint8_t>(states[D3DTSS_ALPHAOP]);
	stage.alphaArguments[0] = static_cast<uint8_t>(states[D3DTSS_ALPHAARG0]);
	stage.alphaArguments[1] = static_cast<uint8_t>(states[D3DTSS_ALPHAARG1]);
	stage.alphaArguments[2] = static_cast<uint8_t>(states[D3DTSS_ALPHAARG2]);
	stage.result = static_cast<uint8_t>(states[D3DTSS_RESULTARG]);
	stage.hasTexture = hasTexture ? 1 : 0;
	return stage;
}

void AddInput(TranslatedShader& shader, std::string& attributes, UINT usage, UINT usageIndex)
{
	const UINT slot = static_cast<UINT>(shader.inputs.size());
	shader.inputs.push_back({ slot, usage, usageIndex });
	attributes += Formatted("\tfloat4 a%u : ATTRIBUTE%u;\n", slot, AttributeIndex(usage, usageIndex));
}

}

VertexKey FixedFunction::VertexKeyOf(const PipelineState& state)
{
	VertexKey key;
	key.transformed = state.declaration && state.declaration->Find(D3DDECLUSAGE_POSITIONT, 0) != nullptr ? 1 : 0;
	const bool ignoresIndices = key.transformed != 0 && state.pixelShader;

	for (UINT stage = 0; stage < kStages; ++stage)
	{
		const DWORD source = ignoresIndices ? stage : state.stages[stage][D3DTSS_TEXCOORDINDEX];
		key.texcoords[stage] = static_cast<uint8_t>((source & kCoordinateSetMask) % kStages);

		if ((source & ~kCoordinateSetMask) != 0)
			ReportOnce("texture coordinates made by the fixed pipeline");
	}

	return key;
}

PixelKey FixedFunction::PixelKeyOf(const PipelineState& state)
{
	PixelKey key;
	key.addsSpecular = state.render[D3DRS_SPECULARENABLE] != 0 ? 1 : 0;

	for (UINT stage = 0; stage < kStages; ++stage)
	{
		const DWORD* const states = state.stages[stage];

		if (states[D3DTSS_COLOROP] == D3DTOP_DISABLE || (!state.textures[stage] && ReadsTexture(states)))
			break;

		key.stages[stage] = StageOf(states, static_cast<bool>(state.textures[stage]));
	}

	return key;
}

TranslatedShader FixedFunction::VertexSource(const VertexKey& key)
{
	TranslatedShader shader;
	std::string attributes = "struct Attributes\n{\n";
	AddInput(shader, attributes, key.transformed != 0 ? D3DDECLUSAGE_POSITIONT : D3DDECLUSAGE_POSITION, 0);
	AddInput(shader, attributes, D3DDECLUSAGE_COLOR, 0);
	AddInput(shader, attributes, D3DDECLUSAGE_COLOR, 1);

	const UINT firstCoordinate = static_cast<UINT>(shader.inputs.size());

	for (UINT set = 0; set < kStages; ++set)
		AddInput(shader, attributes, D3DDECLUSAGE_TEXCOORD, set);

	std::string body = "Interpolated main(Attributes input)\n{\n\tInterpolated output = (Interpolated)0;\n";

	body += key.transformed != 0
		? "\tconst float w = input.a0.w == 0.0 ? 1.0 : rcp(input.a0.w);\n"
		  "\toutput.position = float4(input.a0.xy * toClip.xy + toClip.zw, input.a0.z, 1.0) * w;\n"
		: "\toutput.position = mul(float4(input.a0.xyz, 1.0), transform);\n";

	body += "\toutput.value0 = saturate(input.a1);\n\toutput.value1 = saturate(input.a2);\n";

	for (UINT stage = 0; stage < kStages; ++stage)
		body += Formatted("\toutput.value%u = input.a%u;\n", kFirstCoordinate + stage, firstCoordinate + key.texcoords[stage]);

	shader.source = SharedDeclarations() + attributes + "};\n" + body + "\treturn output;\n}\n";
	return shader;
}

TranslatedShader FixedFunction::PixelSource(const PixelKey& key)
{
	TranslatedShader shader;
	std::string source = std::string(SharedDeclarations()) + PixelRules();
	std::string body = "float4 main(Interpolated input) : SV_Target\n{\n\tconst float4 diffuse = input.value0;\n"
		"\tconst float4 specular = input.value1;\n\tfloat4 current = diffuse;\n\tfloat4 temporary = 0.0;\n";

	for (UINT index = 0; index < kStages && key.stages[index].colourOp != 0; ++index)
	{
		if (key.stages[index].hasTexture != 0)
		{
			shader.samplers |= 1u << index;
			source += Formatted("Texture2D x%u : register(t%u); SamplerState s%u : register(s%u);\n", index, index, index, index);
		}

		body += StageSource(key.stages[index], index);
	}

	if (key.addsSpecular != 0)
		body += "\tcurrent.rgb = saturate(current.rgb + specular.rgb);\n";

	shader.source = source + body + "\tKeepOrDiscard(current.a);\n\treturn current;\n}\n";
	return shader;
}
