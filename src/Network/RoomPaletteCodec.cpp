#include "Network/RoomPaletteCodec.h"

#include "Core/Base64.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

constexpr char kVersion = '1';
constexpr char kSeparator = ':';
constexpr int kColours = 256;
constexpr int kRgbaBytes = 4;
constexpr int kRgbBytes = 3;
constexpr size_t kPackedBytes = kColours * kRgbBytes;
constexpr size_t kPageChars = 1024;
constexpr size_t kTagChars = 2;
constexpr int kMostPicked = 99;
constexpr size_t kMostPickedDigits = 2;
constexpr uint8_t kOpaque = 0xff;

std::string PackPage(const uint8_t* rgba)
{
	std::vector<uint8_t> packed(kPackedBytes);

	for (int i = 0; i < kColours; ++i)
		std::memcpy(&packed[i * kRgbBytes], rgba + i * kRgbaBytes, kRgbBytes);

	return Base64::Encode(packed);
}

bool UnpackPage(const std::string& text, uint8_t* rgba)
{
	std::vector<uint8_t> packed;

	if (!Base64::Decode(text, packed) || packed.size() != kPackedBytes)
		return false;

	for (int i = 0; i < kColours; ++i)
	{
		std::memcpy(rgba + i * kRgbaBytes, &packed[i * kRgbBytes], kRgbBytes);
		rgba[i * kRgbaBytes + kRgbBytes] = kOpaque;
	}

	return true;
}

bool ReadPicked(const std::string& text, int& out)
{
	if (text.empty() || text.size() > kMostPickedDigits ||
		text.find_first_not_of("0123456789") != std::string::npos)
	{
		return false;
	}

	out = std::stoi(text);
	return true;
}

}

const uint8_t* RoomPaletteCodec::Outfit::Page(int member, int sub) const
{
	return (masks[member] & (1u << sub)) != 0 ? pages[member][sub] : nullptr;
}

void RoomPaletteCodec::Outfit::Put(int member, int sub, const uint8_t* rgba)
{
	std::memcpy(pages[member][sub], rgba, kPageBytes);
	masks[member] = static_cast<uint8_t>(masks[member] | (1u << sub));
}

bool RoomPaletteCodec::Outfit::IsEmpty() const
{
	return std::all_of(std::begin(masks), std::end(masks), [](uint8_t mask) { return mask == 0; });
}

std::string RoomPaletteCodec::Encode(const Outfit& outfit)
{
	if (outfit.IsEmpty() || outfit.picked < 0 || outfit.picked > kMostPicked)
		return std::string();

	std::string tags;
	std::string body;

	for (int sub = 0; sub < kSubs; ++sub)
	{
		for (int member = 0; member < kMembers; ++member)
		{
			const uint8_t* const page = outfit.Page(member, sub);

			if (page == nullptr || tags.size() == kMaxPages * kTagChars)
				continue;

			tags.push_back(static_cast<char>('0' + member));
			tags.push_back(static_cast<char>('0' + sub));
			body += PackPage(page);
		}
	}

	return std::string(1, kVersion) + kSeparator + std::to_string(outfit.picked) + kSeparator + tags + kSeparator + body;
}

bool RoomPaletteCodec::Decode(const std::string& text, Outfit& out)
{
	out = {};

	if (text.size() < 2 || text.size() > kMaxTextBytes || text[0] != kVersion || text[1] != kSeparator)
		return false;

	const size_t pickedAt = 2;
	const size_t pickedEnd = text.find(kSeparator, pickedAt);

	if (pickedEnd == std::string::npos || !ReadPicked(text.substr(pickedAt, pickedEnd - pickedAt), out.picked))
		return false;

	const size_t tagsAt = pickedEnd + 1;
	const size_t tagsEnd = text.find(kSeparator, tagsAt);

	if (tagsEnd == std::string::npos)
		return false;

	const size_t tagChars = tagsEnd - tagsAt;
	const size_t pageCount = tagChars / kTagChars;
	const size_t bodyAt = tagsEnd + 1;

	if (tagChars % kTagChars != 0 || pageCount == 0 || pageCount > kMaxPages ||
		text.size() - bodyAt != pageCount * kPageChars)
	{
		return false;
	}

	for (size_t i = 0; i < pageCount; ++i)
	{
		const int member = text[tagsAt + i * kTagChars] - '0';
		const int sub = text[tagsAt + i * kTagChars + 1] - '0';
		uint8_t rgba[kPageBytes];

		if (member < 0 || member >= kMembers || sub < 0 || sub >= kSubs ||
			!UnpackPage(text.substr(bodyAt + i * kPageChars, kPageChars), rgba))
		{
			return false;
		}

		out.Put(member, sub, rgba);
	}

	return true;
}
