#pragma once

#include <d3d9.h>

#include <cstdint>

class HudCanvas
{
public:
	static constexpr float kDesignWidth = 1280.0f;
	static constexpr float kDesignHeight = 720.0f;

	explicit HudCanvas(IDirect3DDevice9* device);
	~HudCanvas();

	HudCanvas(const HudCanvas&) = delete;
	HudCanvas& operator=(const HudCanvas&) = delete;

	explicit operator bool() const { return m_drawing; }

	void Rect(float x, float y, float width, float height, uint32_t colour) const;
	void Outline(float x, float y, float width, float height, uint32_t colour) const;
	void Text(const char* text, float x, float y, uint32_t colour, float scale = 1.0f) const;
	float WidthOf(const char* text, float scale = 1.0f) const;

private:
	float m_scaleX = 1.0f;
	float m_scaleY = 1.0f;
	float m_textScale = 1.0f;
	bool m_drawing = false;
};
