#include "Overlay/Guides/HitboxLegend.h"

#include "Overlay/Window/HitboxOverlay.h"

namespace {

template <int N>
GuidePage Page(const char* title, const char* heading, const GuideRow (&rows)[N])
{
	return { title, heading, rows, N };
}

GuideRow Category(int category)
{
	const char* const summary = HitboxOverlay::CategorySummary(category);
	return { GuideColourFromImGui(HitboxOverlay::CategoryColor(category)),
		HitboxOverlay::CategoryName(category), summary, summary };
}

struct Legend
{
	GuideRow overview[4];
	GuideRow boxes[HitboxOverlay::Category_COUNT];
	GuidePage pages[2];
	GuideContent content;

	Legend()
		: overview{
			{ kGuideNoSwatch, "Turning it on", "Hotkey or Training tab",
				"Turn it on with the hitbox hotkey (F2 by default) or from the Training tab. Offline only." },
			{ kGuideNoSwatch, "A hit", "A hitbox over a hurtbox",
				"A strike connects when a Hitbox overlaps a vulnerable Hurtbox." },
			{ kGuideNoSwatch, "A throw", "Ignores hurtboxes",
				"Grounded throws check distance and throw-invulnerability rather than standard hurtboxes." },
			{ kGuideNoSwatch, "Pushboxes", "Body collision only",
				"Pushboxes keep characters from walking through each other; they never deal or take hits." } }
		, boxes{}
		, pages{}
		, content{}
	{
		for (int i = 0; i < HitboxOverlay::Category_COUNT; ++i)
			boxes[i] = Category(i);

		pages[0] = Page("Overview", "What touches what", overview);
		pages[1] = Page("Box types", "Every box the viewer draws", boxes);
		content = { "HITBOX DISPLAY", pages, static_cast<int>(sizeof(pages) / sizeof(pages[0])) };
	}
};

}

const GuideContent& HitboxLegend::Get()
{
	static const Legend legend;
	return legend.content;
}
