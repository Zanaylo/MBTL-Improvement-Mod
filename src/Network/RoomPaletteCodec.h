#pragma once

#include <cstdint>
#include <string>

namespace RoomPaletteCodec
{
	constexpr int kMembers = 2;
	constexpr int kSubs = 4;
	constexpr int kPageBytes = 1024;
	constexpr int kMaxPages = 4;
	constexpr size_t kMaxTextBytes = 4200;

	struct Outfit
	{
		int picked;
		uint8_t masks[kMembers];
		uint8_t pages[kMembers][kSubs][kPageBytes];

		const uint8_t* Page(int member, int sub) const;
		void Put(int member, int sub, const uint8_t* rgba);
		bool IsEmpty() const;
	};

	std::string Encode(const Outfit& outfit);
	bool Decode(const std::string& text, Outfit& out);
}
