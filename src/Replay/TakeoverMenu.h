#pragma once

#include "Replay/TakeoverSession.h"

struct TakeoverMenuEntry
{
	TakeoverAction action = TakeoverAction::None;
	const char* label = "";
	const char* help = "";
	bool picksSide = false;
	bool enabled = true;
};

namespace TakeoverMenu
{
	constexpr int kMaxEntries = 3;

	int Entries(const TakeoverSession& session, TakeoverMenuEntry (&out)[kMaxEntries]);
}
