#pragma once

#include <string>

namespace GekkoNetPackage
{
	constexpr const char* kId = "gekkonet";
	constexpr const char* kFolder = "GekkoNet";

	bool Install(const std::string& archive, const std::string& folder, std::string& outError);
	void RemoveReplaced(const std::string& folder);
}
