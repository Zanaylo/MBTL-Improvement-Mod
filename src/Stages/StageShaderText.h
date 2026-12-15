#pragma once

#include <string>

namespace StageShaderText
{
	enum class Kind
	{
		None,
		Screen,
		Model,
	};

	constexpr const char* kBrightness = "g_BgBrightness";
	constexpr const char* kGlow = "g_BgGlow";

	Kind KindOf(const std::string& source);
	bool Rewrite(const std::string& source, std::string& out);
}
