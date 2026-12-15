#include "Core/IniStore.h"

DWORD Ini::GetString(const char* section, const char* key, const char* fallback, char* out, DWORD size,
	const char* path)
{
	return GetPrivateProfileStringA(section, key, fallback, out, size, path);
}

UINT Ini::GetInt(const char* section, const char* key, int fallback, const char* path)
{
	return GetPrivateProfileIntA(section, key, fallback, path);
}

DWORD Ini::GetSection(const char* section, char* out, DWORD size, const char* path)
{
	return GetPrivateProfileSectionA(section, out, size, path);
}

BOOL Ini::Write(const char* section, const char* key, const char* value, const char* path)
{
	return WritePrivateProfileStringA(section, key, value, path);
}
