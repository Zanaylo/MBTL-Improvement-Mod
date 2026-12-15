#include "Stages/StageShaderText.h"

namespace {

constexpr const char* kScreenMarker = "PS_TecBgNoSpeculer";
constexpr const char* kScreenLimit = "PS_TecBgPaniSpecular";
constexpr const char* kScreenColour = "(tex_color.rgb * In.color.rgb)";
constexpr const char* kScreenBrightened = "(tex_color.rgb * In.color.rgb * g_BgBrightness)";

constexpr const char* kModelMarker = "Diffuse_PS_Easy";
constexpr const char* kModelColour = "OutColor *= input.Color;";
constexpr const char* kModelGlowing = "OutColor *= input.Color; OutColor.rgb *= g_BgGlow;";
constexpr const char* kLitColour = "torchColor = g_lightDeffuse.rgb;";
constexpr const char* kLitGlowing = "torchColor = g_lightDeffuse.rgb * g_BgGlow;";

bool Holds(const std::string& text, const char* what)
{
	return text.find(what) != std::string::npos;
}

int ReplaceAll(std::string& text, const std::string& from, const std::string& to)
{
	int replaced = 0;

	for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
	{
		text.replace(at, from.size(), to);
		++replaced;
	}

	return replaced;
}

std::string Declared(const char* constant, const std::string& text)
{
	return std::string("float ") + constant + " = 1.0f;\r\n" + text;
}

bool RewriteScreen(const std::string& source, std::string& out)
{
	const size_t limit = source.find(kScreenLimit);
	std::string head = source.substr(0, limit);

	if (ReplaceAll(head, kScreenColour, kScreenBrightened) == 0)
		return false;

	out = Declared(StageShaderText::kBrightness, head + (limit == std::string::npos ? std::string() : source.substr(limit)));
	return true;
}

bool RewriteModel(const std::string& source, std::string& out)
{
	std::string text = source;

	if (ReplaceAll(text, kModelColour, kModelGlowing) == 0)
		return false;

	ReplaceAll(text, kLitColour, kLitGlowing);
	out = Declared(StageShaderText::kGlow, text);
	return true;
}

}

StageShaderText::Kind StageShaderText::KindOf(const std::string& source)
{
	if (Holds(source, kScreenMarker))
		return Kind::Screen;

	return Holds(source, kModelMarker) ? Kind::Model : Kind::None;
}

bool StageShaderText::Rewrite(const std::string& source, std::string& out)
{
	switch (KindOf(source))
	{
	case Kind::Screen:
		return RewriteScreen(source, out);
	case Kind::Model:
		return RewriteModel(source, out);
	default:
		return false;
	}
}
