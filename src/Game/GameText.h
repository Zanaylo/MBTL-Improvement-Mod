#pragma once

#include <cstddef>

namespace GameText
{
	bool Initialize();
	void ResolveTags(const char* source, char* out, size_t capacity);
	void ToUtf8(const char* source, char* out, size_t capacity);
	void ToOverlay(const char* source, char* out, size_t capacity);
}
