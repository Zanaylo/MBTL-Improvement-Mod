#include "Overlay/Hud/HudCanvas.h"

#include "D3D9/DeviceHooks.h"
#include "D3D9/GameFont.h"
#include "D3D9/QuadRenderer.h"
#include "Game/GameOffsets.h"

namespace {

constexpr float kTextHeight = 24.0f;
constexpr float kLine = 1.0f;

bool g_fontTried = false;

bool LoadFont(IDirect3DDevice9* device)
{
	if (!g_fontTried && !GameFont::IsLoaded())
	{
		g_fontTried = true;
		GameFont::Load(device, GameOffsets::Meter::kFontPath);
	}

	return GameFont::IsLoaded() && GameFont::GetLineHeight() > 0.0f;
}

}

HudCanvas::HudCanvas(IDirect3DDevice9* device)
{
	if (device == nullptr || !LoadFont(device))
		return;

	const D3DPRESENT_PARAMETERS& present = DeviceHooks::GetPresentParameters();

	if (present.BackBufferWidth == 0 || present.BackBufferHeight == 0 || !QuadRenderer::Begin(device))
		return;

	m_drawing = true;
	m_scaleX = static_cast<float>(present.BackBufferWidth) / kDesignWidth;
	m_scaleY = static_cast<float>(present.BackBufferHeight) / kDesignHeight;
	m_textScale = kTextHeight * m_scaleY / GameFont::GetLineHeight();
}

HudCanvas::~HudCanvas()
{
	if (m_drawing)
		QuadRenderer::End();
}

void HudCanvas::Rect(float x, float y, float width, float height, uint32_t colour) const
{
	QuadRenderer::FillRect(x * m_scaleX, y * m_scaleY, width * m_scaleX, height * m_scaleY, colour);
}

void HudCanvas::Outline(float x, float y, float width, float height, uint32_t colour) const
{
	Rect(x - kLine, y - kLine, width + 2.0f * kLine, kLine, colour);
	Rect(x - kLine, y + height, width + 2.0f * kLine, kLine, colour);
	Rect(x - kLine, y, kLine, height, colour);
	Rect(x + width, y, kLine, height, colour);
}

void HudCanvas::Text(const char* text, float x, float y, uint32_t colour, float scale) const
{
	GameFont::Draw(text, x * m_scaleX, y * m_scaleY, m_textScale * scale, colour);
}

float HudCanvas::WidthOf(const char* text, float scale) const
{
	return GameFont::MeasureWidth(text, m_textScale * scale) / m_scaleX;
}
