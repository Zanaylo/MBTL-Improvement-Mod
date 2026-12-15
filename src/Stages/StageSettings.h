#pragma once

#include <string>

namespace StageSettings
{
	std::string PathOf(int number);
	bool Exists(int number);

	std::string Read(int number, const char* section, const char* key);
	void Write(int number, const char* section, const char* key, const std::string& value);

	void Update();
	void Flush();
}
