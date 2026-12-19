#pragma once

#include <string>

namespace CharaLook
{
	constexpr int kMembers = 2;

	struct Look
	{
		std::string files[kMembers];
	};

	bool IsStock(const Look& look);
	bool Same(const Look& a, const Look& b);

	std::string ToText(const Look& look);
	bool FromText(const std::string& text, Look& out);
}
