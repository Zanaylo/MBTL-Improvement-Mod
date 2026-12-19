#include "Game/Menus/ColourSelectMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"

#include <vector>

namespace {

namespace Off = GameOffsets::ColourSelect;

constexpr size_t kLoadLength = 2;
constexpr size_t kLoadEaxLength = 1;
constexpr size_t kLoadIndexedLength = 3;
constexpr size_t kAddTableLength = 4;

ColourSelectMap::Addresses g_addresses;
bool g_resolved = false;

ImageSection BodyOf(uint8_t* function)
{
	return { function, ImageScanner::FunctionLength(function) };
}

bool Holds(uint8_t* function, const char* pattern)
{
	return !BytePattern::FindAll(BodyOf(function), pattern).empty();
}

uintptr_t DataAt(uint8_t* function, const char* pattern, size_t operand)
{
	const std::vector<uint8_t*> sites = BytePattern::FindAll(BodyOf(function), pattern);

	if (sites.empty())
		return 0;

	const uintptr_t address = ImageScanner::ReadDword(sites.front() + operand);
	return ImageScanner::InData(address) ? address : 0;
}

uint8_t* FindInput(const uint8_t* list)
{
	for (uint8_t* function : ImageScanner::CallerFunctions(list))
	{
		if (Holds(function, Off::kCancelTest) && Holds(function, Off::kConfirmResult))
			return function;
	}

	return nullptr;
}

uint8_t* FindText(const uint8_t* window)
{
	for (uint8_t* callee : ImageScanner::CallSequence(window))
	{
		if (ImageScanner::ReturnsWith(callee, Off::kTextStack))
			return callee;
	}

	return nullptr;
}

bool ResolvePicker(ColourSelectMap::Addresses& out)
{
	uint8_t* const row = BytePattern::FindOnly(ImageScanner::Code(), Off::kListRow);
	out.list = row != nullptr ? ImageScanner::FunctionStart(row) : nullptr;
	out.input = out.list != nullptr ? FindInput(out.list) : nullptr;

	if (out.input == nullptr)
		return false;

	out.sides = DataAt(out.input, Off::kLoadChara, kLoadLength);
	out.screen = DataAt(out.input, Off::kLoadScreen, kLoadLength);
	out.previews = DataAt(out.input, Off::kLoadPreviews, kLoadEaxLength);
	out.windows = DataAt(out.list, Off::kLoadWindows, kLoadLength);

	return out.sides != 0 && out.screen != 0 && out.previews != 0 && out.windows != 0 &&
		DataAt(out.input, Off::kLoadColour, kLoadLength) == out.sides + Off::kSideColour;
}

bool ResolveWindow(ColourSelectMap::Addresses& out)
{
	const std::vector<uint8_t*> functions =
		ImageScanner::FunctionsReferencing(ImageScanner::FindString(Off::kNameAnchor));

	if (functions.size() != 1)
		return false;

	out.window = functions.front();

	out.text = FindText(out.window);
	out.nameIndex = DataAt(out.window, Off::kLoadNameIndex, kLoadIndexedLength);
	out.nameTable = DataAt(out.window, Off::kAddNameTable, kAddTableLength);

	return out.text != nullptr && out.nameIndex != 0 && out.nameTable != 0;
}

uintptr_t Pointer(uintptr_t address)
{
	return address != 0 ? *reinterpret_cast<const uint32_t*>(address) : 0;
}

}

bool ColourSelectMap::Initialize()
{
	if (g_resolved)
		return true;

	Addresses found;

	if (!ImageScanner::Initialize() || !ResolvePicker(found) || !ResolveWindow(found))
	{
		LOG("ColourSelectMap: input %p, list %p, window %p, text %p, sides 0x%X, so there are no EX colours",
			found.input, found.list, found.window, found.text, static_cast<unsigned>(found.sides));
		return false;
	}

	g_addresses = found;
	g_resolved = true;

	Anchors::Record("Colour picker", reinterpret_cast<uintptr_t>(found.input), "saved palettes in character select");
	Anchors::Record("Colour picker window", reinterpret_cast<uintptr_t>(found.window));
	return true;
}

const ColourSelectMap::Addresses& ColourSelectMap::Get()
{
	return g_addresses;
}

int* ColourSelectMap::Chara(int side)
{
	return reinterpret_cast<int*>(g_addresses.sides + side * Off::kSideStride);
}

int* ColourSelectMap::Colour(int side)
{
	return reinterpret_cast<int*>(g_addresses.sides + side * Off::kSideStride + Off::kSideColour);
}

int* ColourSelectMap::SecondRow(int side)
{
	const uintptr_t screen = Pointer(g_addresses.screen);

	if (screen == 0)
		return nullptr;

	return reinterpret_cast<int*>(screen + side * Off::kScreenSideStride + Off::kScreenSecondRow);
}

uintptr_t ColourSelectMap::Window(int side)
{
	const uintptr_t windows = Pointer(g_addresses.windows);
	return windows != 0 ? windows + side * Off::kWindowStride : 0;
}

uintptr_t ColourSelectMap::PreviewOwner(int side, int member)
{
	const uintptr_t previews = Pointer(g_addresses.previews);

	if (previews == 0)
		return 0;

	const uintptr_t preview = previews + side * Off::kPreviewStride;

	if (Pointer(preview + Off::kPreviewReady) == 0)
		return 0;

	return preview + Off::kPreviewOwner + member * Off::kPreviewMemberStride;
}

uint8_t* ColourSelectMap::NameSwatch(int picked, int colour, int swatch)
{
	const int row = *reinterpret_cast<const int*>(g_addresses.nameIndex + picked * sizeof(int));

	if (row < 0)
		return nullptr;

	return reinterpret_cast<uint8_t*>(g_addresses.nameTable + row * Off::kNameCharaStride +
		colour * Off::kNameStride + Off::kNameSwatch + swatch * sizeof(uint32_t));
}
