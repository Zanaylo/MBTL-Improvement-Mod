#include "D3D9/Direct3D11/Notices.h"

#include "Core/logger.h"

namespace {

constexpr int kMostNotices = 48;

const char* g_reported[kMostNotices] = {};
int g_count = 0;

}

void Device11::ReportOnce(const char* what)
{
	for (int index = 0; index < g_count; ++index)
	{
		if (g_reported[index] == what)
			return;
	}

	if (g_count == kMostNotices)
		return;

	g_reported[g_count++] = what;
	LOG("[Direct3D11] not drawn as in Direct3D 9: %s", what);
}
