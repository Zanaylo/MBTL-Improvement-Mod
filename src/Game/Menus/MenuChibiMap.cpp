#include "Game/Menus/MenuChibiMap.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

#include <algorithm>

namespace {

namespace Off = GameOffsets::MenuChibi;

uintptr_t g_widgets[MenuChibiMap::kMostWidgets] = {};
int g_count = 0;

uintptr_t ConstructorOf(const uint8_t* site)
{
	const uint8_t* const operand = site + Off::kConstructorAt;
	return reinterpret_cast<uintptr_t>(operand) + sizeof(uint32_t) + ImageScanner::ReadDword(operand);
}

void Add(uintptr_t widget)
{
	uintptr_t* const end = g_widgets + g_count;

	if (g_count == MenuChibiMap::kMostWidgets || std::find(g_widgets, end, widget) != end)
		return;

	g_widgets[g_count++] = widget;
	Anchors::Record("Menu chibi", widget, "custom palettes on YOUR CHARACTER");
}

}

bool MenuChibiMap::Initialize()
{
	g_count = 0;
	const uint8_t* const network = BytePattern::FindOnly(ImageScanner::Code(), Off::kNetworkConstructed);

	if (network == nullptr)
	{
		LOG("menu chibi: the network menu's character was not found, custom palettes stay off it");
		return false;
	}

	Add(ImageScanner::ReadDword(network + Off::kWidgetAt));

	for (const uint8_t* const site : BytePattern::FindAll(ImageScanner::Code(), Off::kConstructed))
	{
		if (ConstructorOf(site) == ConstructorOf(network))
			Add(ImageScanner::ReadDword(site + Off::kWidgetAt));
	}

	return true;
}

int MenuChibiMap::Count()
{
	return g_count;
}

uintptr_t MenuChibiMap::Widget(int index)
{
	return index >= 0 && index < g_count ? g_widgets[index] : 0;
}

bool MenuChibiMap::Read(int index, ChibiHolder::Holder& out)
{
	const uintptr_t widget = Widget(index);
	uint32_t state = 0;

	return widget != 0 && TryRead(widget, state) && state != 0 && ChibiHolder::Read(widget + Off::kHolder, out);
}
