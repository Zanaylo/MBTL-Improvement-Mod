#include "Core/Foreground.h"

#include <Windows.h>

bool Foreground::IsThisProcess()
{
	const HWND foreground = GetForegroundWindow();
	if (foreground == nullptr)
		return false;

	DWORD processId = 0;
	GetWindowThreadProcessId(foreground, &processId);
	return processId == GetCurrentProcessId();
}
