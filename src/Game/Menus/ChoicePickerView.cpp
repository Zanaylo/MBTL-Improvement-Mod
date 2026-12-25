#include "Game/Menus/ChoicePickerView.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace {

constexpr float kDesignWidth = 1280.0f;
constexpr float kDesignHeight = 720.0f;
constexpr float kPanelWidth = 420.0f;
constexpr float kCenterY = 368.0f;
constexpr float kTitleHeight = 40.0f;
constexpr float kRowHeight = 34.0f;
constexpr float kPadding = 10.0f;
constexpr float kFontSize = 17.5f;
constexpr float kRounding = 4.0f;

constexpr ImU32 kDim = IM_COL32(4, 8, 20, 150);
constexpr ImU32 kPanel = IM_COL32(10, 22, 50, 250);
constexpr ImU32 kTitleBar = IM_COL32(24, 56, 112, 255);
constexpr ImU32 kBorder = IM_COL32(118, 206, 255, 230);
constexpr ImU32 kSelectedRow = IM_COL32(30, 112, 212, 255);
constexpr ImU32 kText = IM_COL32(218, 232, 248, 255);
constexpr ImU32 kSelectedText = IM_COL32(255, 255, 255, 255);

void DrawCentred(ImDrawList* draw, const char* text, float x, float y, float room, float height, float size, ImU32 colour)
{
	ImFont* const font = ImGui::GetFont();
	const float full = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
	const float fitted = full > room ? size * room / full : size;
	const ImVec2 area = font->CalcTextSizeA(fitted, FLT_MAX, 0.0f, text);
	draw->AddText(font, fitted, ImVec2(x - area.x * 0.5f, y + (height - area.y) * 0.5f), colour, text);
}

}

void ChoicePickerView::Draw(ImDrawList* draw, float width, float height) const
{
	if (!open || rows <= 0)
		return;

	const float scale = (std::min)(width / kDesignWidth, height / kDesignHeight);
	const float row = kRowHeight * scale;
	const float titleHeight = kTitleHeight * scale;
	const float pad = kPadding * scale;
	const float font = kFontSize * scale;
	const float panelWidth = kPanelWidth * scale;
	const float panelHeight = titleHeight + row * static_cast<float>(rows) + pad * 2.0f;
	const float centre = width * 0.5f;
	const float left = centre - panelWidth * 0.5f;
	const float top = kCenterY / kDesignHeight * height - panelHeight * 0.5f;
	const ImVec2 end(left + panelWidth, top + panelHeight);
	const float room = panelWidth - pad * 4.0f;

	draw->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(width, height), kDim);
	draw->AddRectFilled(ImVec2(left, top), end, kPanel, kRounding * scale);
	draw->AddRectFilled(ImVec2(left, top), ImVec2(end.x, top + titleHeight), kTitleBar, kRounding * scale,
		ImDrawFlags_RoundCornersTop);
	draw->AddRect(ImVec2(left, top), end, kBorder, kRounding * scale, scale);

	char heading[128] = {};
	sprintf_s(heading, "%s  (%d/%d)", title, selected + 1, count);
	DrawCentred(draw, heading, centre, top, room, titleHeight, font, kSelectedText);

	for (int i = 0; i < rows; ++i)
	{
		const float y = top + titleHeight + pad + row * static_cast<float>(i);
		const bool current = first + i == selected;

		if (current)
			draw->AddRectFilled(ImVec2(left + pad, y), ImVec2(end.x - pad, y + row), kSelectedRow, kRounding * scale);

		DrawCentred(draw, choices[i], centre, y, room, row, font, current ? kSelectedText : kText);
	}
}
