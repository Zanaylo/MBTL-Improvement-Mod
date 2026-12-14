#pragma once

#include <imgui.h>

namespace ModStyle
{
	inline constexpr ImVec4 kAccent(0.220f, 0.659f, 0.961f, 1.00f);
	inline constexpr ImVec4 kAccentBright(0.420f, 0.784f, 1.000f, 1.00f);
	inline constexpr ImVec4 kAccentDark(0.075f, 0.195f, 0.310f, 1.00f);
	inline constexpr ImVec4 kAccentHover(0.125f, 0.305f, 0.465f, 1.00f);
	inline constexpr ImVec4 kAccentText(0.020f, 0.055f, 0.095f, 1.00f);
	inline constexpr ImVec4 kCard(0.067f, 0.082f, 0.114f, 0.96f);
	inline constexpr ImVec4 kCardEdge(0.125f, 0.165f, 0.235f, 1.00f);
	inline constexpr ImVec4 kText(0.925f, 0.945f, 0.976f, 1.00f);
	inline constexpr ImVec4 kMuted(0.525f, 0.592f, 0.690f, 1.00f);
	inline constexpr ImVec4 kProblem(0.340f, 0.078f, 0.125f, 0.68f);
	inline constexpr ImVec4 kProblemEdge(0.957f, 0.247f, 0.369f, 0.85f);

	void Apply(ImGuiStyle& style);
}
